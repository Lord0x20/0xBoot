#include "e820.h"
#include "dbg.h"

static u8 cmos_read(u8 reg) {
    outb(0x70, reg);
    return inb(0x71);
}

static u32 cmos16(u8 reg) {
    return cmos_read(reg) | ((u32)cmos_read(reg + 1) << 8);
}

/* CMOS-поля как у Bochs/QEMU/SeaBIOS:
 * 0x30/31 — KB выше 1M (до 64M), 0x34/35 — 64K-блоки 16M..4G,
 * 0x5b..0x5d — 64K-блоки выше 4G.
 * на реальной X230 эти поля заполнит наш raminit (шаг 3b) из SPD. */
u32 e820_ram_top(void) {
    u32 ext_kb = cmos16(0x30);
    u32 hi64k = cmos16(0x34);

    if (hi64k)
        return (16u << 20) + (hi64k << 16);
    if (ext_kb)
        return (1u << 20) + (ext_kb << 10);
    return 0;
}

u64 e820_ram_above4g(void) {
    u64 blocks = cmos_read(0x5b) | ((u64)cmos_read(0x5c) << 8) |
                 ((u64)cmos_read(0x5d) << 16);
    return blocks << 16;
}

static u32 add(struct e820_entry *m, u32 n, u32 max, u64 base, u64 len, u32 type) {
    if (n < max) {
        m[n].base = base;
        m[n].len = len;
        m[n].type = type;
        n++;
    }
    return n;
}

u32 e820_build(struct e820_entry *m, u32 max) {
    u32 top = e820_ram_top();
    u64 above = e820_ram_above4g();
    u32 n = 0;

    n = add(m, n, max, 0, 0x9FC00, E820_USABLE);
    n = add(m, n, max, 0x9FC00, 0x100000 - 0x9FC00, E820_RESERVED);
    if (top > 0x100000) {
        /* 0x3F0000 — наши ACPI-таблицы, отдаём ядру как reserved */
        n = add(m, n, max, 0x100000, 0x3F0000 - 0x100000, E820_USABLE);
        n = add(m, n, max, 0x3F0000, 0x1000, E820_RESERVED);
        n = add(m, n, max, 0x3F1000, (u64)top - 0x3F1000, E820_USABLE);
    }
    if (above)
        n = add(m, n, max, 0x100000000ull, above, E820_USABLE);
    return n;
}

void e820_print(const struct e820_entry *m, u32 n) {
    for (u32 i = 0; i < n; i++) {
        dbg_puts("e820: ");
        dbg_hex64(m[i].base);
        dbg_puts("-");
        dbg_hex64(m[i].base + m[i].len - 1);
        dbg_puts(m[i].type == E820_USABLE ? " usable\n" : " reserved\n");
    }
}
