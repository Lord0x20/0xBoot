/* Загрузка Linux по 64-bit boot protocol (Documentation/arch/x86/boot.rst):
 * bzImage + initrd с FAT32, zero page в 0x10000, cmdline в 0x20000,
 * прыжок на load+0x200 с %rsi = boot_params.
 */
#include "linux.h"
#include "dbg.h"
#include "fat.h"
#include "util.h"
#include "acpi.h"

#define BP_ADDR  0x10000ul
#define CMD_ADDR 0x20000ul

static u16 g16(const u8 *p) { return (u16)(p[0] | (p[1] << 8)); }

static u32 g32(const u8 *p) {
    return (u32)p[0] | ((u32)p[1] << 8) | ((u32)p[2] << 16) | ((u32)p[3] << 24);
}

static u64 g64(const u8 *p) {
    return (u64)g32(p) | ((u64)g32(p + 4) << 32);
}

static void p32(u8 *p, u32 v) {
    p[0] = (u8)v;
    p[1] = (u8)(v >> 8);
    p[2] = (u8)(v >> 16);
    p[3] = (u8)(v >> 24);
}

static void p64(u8 *p, u64 v) {
    p32(p, (u32)v);
    p32(p + 4, (u32)(v >> 32));
}

extern void linux_enter(u64 entry, u64 boot_params, const void *gdtr);

int linux_boot(struct ahci *a, const struct e820_entry *map, u32 n, u32 ram_top) {
    struct fat f;
    u32 kc, ksz, ic, isz;

    if (fat_init(&f, a)) {
        dbg_puts("linux: нет fat32\n");
        return -1;
    }
    if (fat_find(&f, "BZIMAGE", &kc, &ksz) || fat_find(&f, "INITRD", &ic, &isz)) {
        dbg_puts("linux: нет BZIMAGE/INITRD\n");
        return -1;
    }

    u8 h[0x300];
    if (fat_read(&f, kc, 0, h, sizeof(h))) {
        dbg_puts("linux: заголовок не читается\n");
        return -1;
    }
    if (h[0x202] != 'H' || h[0x203] != 'd' || h[0x204] != 'r' || h[0x205] != 'S' ||
        h[0x1FE] != 0x55 || h[0x1FF] != 0xAA) {
        dbg_puts("linux: не bzImage (нет HdrS)\n");
        return -1;
    }
    if (!(g16(h + 0x236) & 1)) {
        dbg_puts("linux: нет 64-bit entry\n");
        return -1;
    }

    u32 sects = h[0x1F1] ? h[0x1F1] : 4;
    u32 koff = (sects + 1) * 512;
    u32 init_size = g32(h + 0x260);
    u64 pref = g64(h + 0x258);
    u64 load = pref;

    if (load < 0x100000 || (load & 0x1FFFFF) || load + init_size > ram_top)
        load = 0x100000;
    if (ksz <= koff || ksz - koff > init_size || load + init_size > ram_top) {
        dbg_puts("linux: не лезет в RAM\n");
        return -1;
    }

    u32 klen = ksz - koff;
    dbg_puts("linux: bzImage ");
    dbg_dec(ksz >> 10);
    dbg_puts(" KB -> 0x");
    dbg_hex((u32)load);
    dbg_puts("\n");
    if (fat_read(&f, kc, koff, (void *)(unsigned long)load, klen)) {
        dbg_puts("linux: ядро не читается\n");
        return -1;
    }

    /* initrd — в конец RAM; окно init_size от load не задеваем */
    u32 iaddr = ((ram_top - isz) & ~0xFFFu);
    if (iaddr < load + init_size || iaddr + isz > ram_top) {
        dbg_puts("linux: нет места под initrd\n");
        return -1;
    }
    if (fat_read(&f, ic, 0, (void *)(unsigned long)iaddr, isz)) {
        dbg_puts("linux: initrd не читается\n");
        return -1;
    }

    /* zero page */
    u8 *bp = (u8 *)(unsigned long)BP_ADDR;
    memset(bp, 0, 4096);
    u32 hlen = 0x202 + h[0x201] - 0x1F1;
    if (hlen > 0x400)
        return -1;
    memcpy(bp + 0x1F1, h + 0x1F1, hlen);
    bp[0x210] = 0xFF;                   /* type_of_loader: нет id */
    p64(bp + 0x070, ACPI_RSDP);         /* acpi_rsdp_addr */
    p32(bp + 0x214, (u32)load);         /* code32_start = куда положили */
    p32(bp + 0x218, iaddr);             /* ramdisk_image */
    p32(bp + 0x21C, isz);               /* ramdisk_size */
    p32(bp + 0x228, CMD_ADDR);          /* cmd_line_ptr */

    bp[0x1E8] = (u8)n;
    u8 *e = bp + 0x2D0;
    for (u32 i = 0; i < n; i++) {
        p64(e, map[i].base);
        p64(e + 8, map[i].len);
        p32(e + 16, map[i].type);
        e += 20;
    }

    static const char cmd[] = "console=uart8250,io,0x3F8,115200n8 earlycon=uart8250,io,0x3F8,115200n8 nokaslr";
    memcpy((void *)(unsigned long)CMD_ADDR, cmd, sizeof(cmd));

    /* GDT для входа: ядро хочет CS=0x10 (code64), DS/ES/SS=0x18 (data) */
    u64 gdt[4] = { 0, 0, 0x00AF9A000000FFFFull, 0x00CF92000000FFFFull };
    struct {
        u16 limit;
        u64 base;
    } __attribute__((packed)) gdtr;
    gdtr.limit = (u16)(sizeof(gdt) - 1);
    gdtr.base = (u64)(unsigned long)gdt;

    dbg_puts("linux: initrd 0x");
    dbg_hex(iaddr);
    dbg_puts(" +");
    dbg_dec(isz);
    dbg_puts(", entry 0x");
    dbg_hex((u32)(load + 0x200));
    dbg_puts("\n");

    linux_enter(load + 0x200, BP_ADDR, &gdtr);
    return -1;
}
