/* ACPI: RSDP + RSDT + XSDT + MADT + MCFG + HPET + FADT(+FACS, DSDT)
 * всё в фикс. области RAM 0x3F0000 (e820: reserved).
 */
#include "acpi.h"
#include "dbg.h"
#include "board.h"
#include "pch.h"
#include "util.h"

#define ACPI_MEM   0x3F0000ul
#define RSDP_ADDR  ACPI_RSDP
#define RSDT_ADDR  (ACPI_MEM + 0x100)
#define XSDT_ADDR  (ACPI_MEM + 0x200)
#define MADT_ADDR  (ACPI_MEM + 0x400)
#define MCFG_ADDR  (ACPI_MEM + 0x600)
#define HPET_ADDR  (ACPI_MEM + 0x700)
#define DSDT_ADDR  (ACPI_MEM + 0x800)
#define FACS_ADDR  (ACPI_MEM + 0x900)
#define FADT_ADDR  (ACPI_MEM + 0xA00)

static void put16(u8 *p, u16 v) {
    p[0] = (u8)v;
    p[1] = (u8)(v >> 8);
}

static void put32(u8 *p, u32 v) {
    p[0] = (u8)v;
    p[1] = (u8)(v >> 8);
    p[2] = (u8)(v >> 16);
    p[3] = (u8)(v >> 24);
}

static void put64(u8 *p, u64 v) {
    put32(p, (u32)v);
    put32(p + 4, (u32)(v >> 32));
}

static u32 get32(const u8 *p) {
    return (u32)p[0] | ((u32)p[1] << 8) | ((u32)p[2] << 16) | ((u32)p[3] << 24);
}

static u64 get64(const u8 *p) {
    return (u64)get32(p) | ((u64)get32(p + 4) << 32);
}

/* 36-байтный заголовок описания таблицы */
static void hdr(u8 *t, const char *sig, u32 len, u8 rev) {
    memcpy(t, sig, 4);
    put32(t + 4, len);
    t[8] = rev;
    t[9] = 0;
    memcpy(t + 10, "0xBoot", 6);
    memcpy(t + 16, "0xBOOT  ", 8);
    put32(t + 24, 1);
    memcpy(t + 28, "0xBT", 4);
    put32(t + 32, 1);
}

static void fix_csum(u8 *t, u32 len) {
    t[9] = 0;
    u8 s = 0;
    for (u32 i = 0; i < len; i++)
        s += t[i];
    t[9] = (u8)(0 - s);
}

static int sum_zero(const u8 *p, u32 len) {
    u8 s = 0;
    while (len--)
        s += *p++;
    return s == 0;
}

static u32 cpu_count(void) {
    u32 a, b, c, d;
    __asm__ volatile ("cpuid" : "=a"(a), "=b"(b), "=c"(c), "=d"(d) : "a"(1), "c"(0));
    u32 n = (b >> 16) & 0xFF;   /* max logical processors */
    return n ? n : 1;
}

static void build_madt(void) {
    u8 t[128];
    memset(t, 0, sizeof(t));

    u32 ncpu = cpu_count();
    u8 *p = t + 36;
    put32(p, 0xFEE00000u);      /* local APIC */
    put32(p + 4, 1);            /* PCAT_COMPAT */
    p += 8;

    for (u32 i = 0; i < ncpu; i++) {    /* processor local APIC */
        *p++ = 0; *p++ = 8;
        *p++ = (u8)i;                   /* acpi id */
        *p++ = (u8)i;                   /* apic id */
        put32(p, 1);                    /* enabled */
        p += 4;
    }

    *p++ = 1; *p++ = 12;                /* I/O APIC */
    *p++ = 0; *p++ = 0;
    put32(p, 0xFEC00000u);
    p += 4;
    put32(p, 0);
    p += 4;

    *p++ = 2; *p++ = 10;                /* irq0 -> gsi2 */
    *p++ = 0; *p++ = 0;
    put32(p, 2);
    p += 4;
    *p++ = 0; *p++ = 0;

    u32 len = (u32)(p - t);
    hdr(t, "APIC", len, 4);
    fix_csum(t, len);
    memcpy((void *)(unsigned long)MADT_ADDR, t, len);
}

static void build_mcfg(void) {
    u8 t[64];
    memset(t, 0, sizeof(t));
    hdr(t, "MCFG", 60, 1);
    put64(t + 44, pch_ecam());          /* allocation entry: base */
    t[52] = 0;                          /* seg lo */
    t[53] = 0;                          /* seg hi */
    t[54] = 0;                          /* bus start */
    t[55] = 0xFF;                       /* bus end */
    fix_csum(t, 60);
    memcpy((void *)(unsigned long)MCFG_ADDR, t, 60);
}

static void build_hpet(void) {
    u8 t[64];
    memset(t, 0, sizeof(t));
    hdr(t, "HPET", 56, 1);
    put32(t + 36, *(volatile u32 *)(unsigned long)HPET_BASE);   /* event timer block id */
    t[40] = 0;                          /* GAS: system memory */
    t[41] = 64;                         /* bit width */
    put64(t + 44, HPET_BASE);
    fix_csum(t, 56);
    memcpy((void *)(unsigned long)HPET_ADDR, t, 56);
}

/* DSDT (AML сгенерирован tools/mkdsdt.py, см. там ASL-эквивалент):
 *   Name (_S5, Package (4) { 0,0,0,0 })       — poweroff через PM1_CNT
 *   Scope (\_SB) {
 *     Device (PCI0) { _HID PNP0A03, _ADR 0, _CRS: bus 0..ff, io 0xD00..0xffff,
 *                     mem 0x80000000..0xfebfffff }
 *     Device (MRES) { _HID PNP0C02, _CRS: Memory32Fixed(0xe0000000, 0x10000000) }
 *   }                                          — MRES = ECAM reserved
 */
static const u8 dsdt_aml[] = {
    0x08, 0x5F, 0x53, 0x35, 0x5F, 0x12, 0x06, 0x04, 0x00, 0x00, 0x00, 0x00,
    0x10, 0x42, 0x09, 0x5C, 0x5F, 0x53, 0x42, 0x5F, 0x5B, 0x82, 0x4B, 0x05,
    0x50, 0x43, 0x49, 0x30, 0x08, 0x5F, 0x48, 0x49, 0x44, 0x0C, 0x41, 0xD0,
    0x0A, 0x03, 0x08, 0x5F, 0x41, 0x44, 0x52, 0x00, 0x08, 0x5F, 0x43, 0x52,
    0x53, 0x11, 0x3F, 0x0A, 0x3C, 0x88, 0x0D, 0x00, 0x02, 0x0C, 0x00, 0x00,
    0x00, 0x00, 0x00, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x01, 0x88, 0x0D, 0x00,
    0x01, 0x0C, 0x03, 0x00, 0x00, 0x00, 0x0D, 0xFF, 0xFF, 0x00, 0x00, 0x00,
    0xF3, 0x87, 0x17, 0x00, 0x00, 0x0C, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x80, 0xFF, 0xFF, 0xBF, 0xFE, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0xC0, 0x7E, 0x79, 0x00, 0x5B, 0x82, 0x2C, 0x4D, 0x52, 0x45, 0x53,
    0x08, 0x5F, 0x48, 0x49, 0x44, 0x0C, 0x41, 0xD0, 0x0C, 0x02, 0x08, 0x5F,
    0x55, 0x49, 0x44, 0x00, 0x08, 0x5F, 0x43, 0x52, 0x53, 0x11, 0x11, 0x0A,
    0x0E, 0x86, 0x09, 0x00, 0x01, 0x00, 0x00, 0x00, 0xE0, 0x00, 0x00, 0x00,
    0x10, 0x79, 0x00,
};

/* смещения полей _CRS внутри dsdt_aml (tools/mkdsdt.py) */
#define AML_IO_MIN  77
#define AML_IO_MAX  79
#define AML_IO_LEN  83
#define AML_MEM_MIN 95
#define AML_MEM_MAX 99
#define AML_MEM_LEN 107

static void build_dsdt(void) {
    u8 t[256];
    u32 len = 36 + (u32)sizeof(dsdt_aml);
    u8 *aml = t + 36;

    memset(t, 0, sizeof(t));
    hdr(t, "DSDT", len, 2);
    memcpy(aml, dsdt_aml, sizeof(dsdt_aml));

    /* окна PCI0._CRS — из board */
    put16(aml + AML_IO_MIN, (u16)board.pci_io_lo);
    put16(aml + AML_IO_MAX, (u16)board.pci_io_hi);
    put16(aml + AML_IO_LEN, (u16)(board.pci_io_hi - board.pci_io_lo + 1));
    put32(aml + AML_MEM_MIN, board.pci_mem_lo);
    put32(aml + AML_MEM_MAX, board.pci_mem_hi);
    put32(aml + AML_MEM_LEN, board.pci_mem_hi - board.pci_mem_lo + 1);

    fix_csum(t, len);
    memcpy((void *)(unsigned long)DSDT_ADDR, t, len);
}

static void build_facs(void) {
    u8 t[64];
    memset(t, 0, sizeof(t));
    memcpy(t, "FACS", 4);
    put32(t + 4, 64);
    t[32] = 1;                          /* version */
    memcpy((void *)(unsigned long)FACS_ADDR, t, 64);
}

/* GAS: space, bit width, bit offset, access width, address */
static void gas(u8 *p, u8 space, u8 bits, u8 access, u64 addr) {
    p[0] = space;
    p[1] = bits;
    p[2] = 0;
    p[3] = access;
    put64(p + 4, addr);
}

static void build_fadt(void) {
    u8 t[244];
    memset(t, 0, sizeof(t));
    hdr(t, "FACP", 244, 4);
    put32(t + 36, FACS_ADDR);
    put32(t + 40, DSDT_ADDR);
    t[44] = 1;                          /* int_model: multiple APIC */
    t[45] = 1;                          /* preferred_pm_profile */
    put16(t + 46, 9);                   /* sci_int */
    put32(t + 48, 0);                   /* smi_cmd: 0 — SCI_EN уже взведён */
    put32(t + 56, PCH_PMBASE);          /* pm1a_evt_blk */
    put32(t + 64, PCH_PMBASE + 4);      /* pm1a_cnt_blk */
    put32(t + 76, PCH_PMBASE + 8);      /* pm_tmr_blk */
    put32(t + 80, PCH_PMBASE + 0x20);   /* gpe0_blk */
    t[88] = 4;                          /* pm1_evt_len */
    t[89] = 2;                          /* pm1_cnt_len */
    t[91] = 4;                          /* pm_tmr_len */
    t[92] = 16;                         /* gpe0_blk_len */
    put16(t + 96, 0xFFF);               /* p_lvl2_lat: нет C2 */
    put16(t + 98, 0xFFF);               /* p_lvl3_lat: нет C3 */
    t[108] = 0x32;                      /* century */
    put16(t + 109, 0x0002);             /* iapc_boot_arch: 8042 */
    put32(t + 112, 0x84A5u);            /* flags: WBINVD|C1|SLP_BTN|RTC_S4|RST_REG|PLAT_CLK */
    t[116] = 1;                         /* reset_reg: system I/O, 8 бит */
    t[117] = 8;
    put64(t + 120, 0xCF9);
    t[128] = 0x06;                      /* reset_value */
    put64(t + 132, FACS_ADDR);          /* x_firmware_ctrl */
    put64(t + 140, DSDT_ADDR);          /* x_dsdt */
    gas(t + 148, 1, 32, 0, PCH_PMBASE);
    gas(t + 172, 1, 16, 0, PCH_PMBASE + 4);
    gas(t + 208, 1, 32, 0, PCH_PMBASE + 8);
    gas(t + 220, 1, 128, 0, PCH_PMBASE + 0x20);
    fix_csum(t, 244);
    memcpy((void *)(unsigned long)FADT_ADDR, t, 244);
}

void acpi_build(void) {
    build_madt();
    build_mcfg();
    build_hpet();
    build_dsdt();
    build_facs();
    build_fadt();

    static const u32 tables[4] = { MADT_ADDR, MCFG_ADDR, HPET_ADDR, FADT_ADDR };

    /* RSDT (v1, 32-битные указатели) */
    u8 r[64];
    memset(r, 0, sizeof(r));
    hdr(r, "RSDT", 36 + sizeof(tables), 1);
    for (u32 i = 0; i < 4; i++)
        put32(r + 36 + i * 4, tables[i]);
    fix_csum(r, 36 + sizeof(tables));
    memcpy((void *)(unsigned long)RSDT_ADDR, r, 36 + sizeof(tables));

    /* XSDT */
    u8 x[64];
    memset(x, 0, sizeof(x));
    hdr(x, "XSDT", 36 + 4 * 8, 1);
    for (u32 i = 0; i < 4; i++)
        put64(x + 36 + i * 8, tables[i]);
    fix_csum(x, 36 + 4 * 8);
    memcpy((void *)(unsigned long)XSDT_ADDR, x, 36 + 4 * 8);

    /* RSDP 2.0 */
    u8 *p = (u8 *)(unsigned long)RSDP_ADDR;
    memset(p, 0, 36);
    memcpy(p, "RSD PTR ", 8);
    memcpy(p + 9, "0xBoot", 6);
    p[15] = 2;                          /* rev 2.0 */
    put32(p + 16, RSDT_ADDR);
    put32(p + 20, 36);
    put64(p + 24, XSDT_ADDR);

    u8 s = 0;
    for (u32 i = 0; i < 20; i++)
        s += p[i];
    p[8] = (u8)(0 - s);                 /* checksum v1 */

    s = 0;
    for (u32 i = 0; i < 36; i++)
        s += p[i];
    p[32] = (u8)(0 - s);                /* extended checksum */
}

int acpi_verify(void) {
    const u8 *r = (const u8 *)(unsigned long)RSDP_ADDR;

    if (r[0] != 'R' || r[1] != 'S' || r[2] != 'D' || r[3] != ' ')
        return -1;
    if (!sum_zero(r, 20) || !sum_zero(r, 36))
        return -2;

    const u8 *x = (const u8 *)(unsigned long)get64(r + 24);
    if (x[0] != 'X' || x[1] != 'S' || x[2] != 'D' || x[3] != 'T')
        return -3;
    u32 len = get32(x + 4);
    if (len < 36 || !sum_zero(x, len))
        return -4;

    u32 n = (len - 36) / 8;
    const u8 *fadt = 0;
    for (u32 i = 0; i < n; i++) {
        u64 ta = get64(x + 36 + i * 8);
        const u8 *t = (const u8 *)(unsigned long)ta;
        u32 tl = get32(t + 4);
        if (tl < 36 || !sum_zero(t, tl))
            return -5;
        if (get32((const u8 *)(unsigned long)RSDT_ADDR + 36 + i * 4) != (u32)ta)
            return -6;
        if (t[0] == 'F' && t[1] == 'A' && t[2] == 'C' && t[3] == 'P')
            fadt = t;
    }
    if (!fadt)
        return -7;

    /* FADT -> DSDT, FACS, reset_reg */
    if (get32(fadt + 40) != DSDT_ADDR || get64(fadt + 140) != DSDT_ADDR)
        return -8;
    const u8 *d = (const u8 *)(unsigned long)DSDT_ADDR;
    if (d[0] != 'D' || d[1] != 'S' || d[2] != 'D' || d[3] != 'T' ||
        !sum_zero(d, get32(d + 4)))
        return -9;
    const u8 *facs = (const u8 *)(unsigned long)get32(fadt + 36);
    if (facs[0] != 'F' || facs[1] != 'A' || facs[2] != 'C' || facs[3] != 'S')
        return -10;
    if (get64(fadt + 120) != 0xCF9 || fadt[128] != 0x06 || get32(fadt + 64) != PCH_PMBASE + 4)
        return -11;

    return (int)n;
}
