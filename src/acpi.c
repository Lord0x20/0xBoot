/* ACPI: RSDP + RSDT + XSDT + MADT + MCFG + HPET + FADT(+FACS, DSDT)
 * all in a fixed RAM area at 0x3F0000 (e820: reserved).
 */
#include "acpi.h"
#include "dbg.h"
#include "board.h"
#include "pch.h"
#include "util.h"
#include "le.h"
#include "dsdt_aml.h"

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

/* 36-byte description table header */
static void hdr(u8 *t, const char *sig, u32 len, u8 rev) {
    memcpy(t, sig, 4);
    wr32le(t + 4, len);
    t[8] = rev;
    t[9] = 0;
    memcpy(t + 10, "0xBoot", 6);
    memcpy(t + 16, "0xBOOT  ", 8);
    wr32le(t + 24, 1);
    memcpy(t + 28, "0xBT", 4);
    wr32le(t + 32, 1);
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
    u8 t[256];
    memset(t, 0, sizeof(t));

    u32 ncpu = cpu_count();
    if (ncpu > 16)
        ncpu = 16;                  /* 36 + 8 + 8*16 + 12 + 10 < sizeof(t) */
    u8 *p = t + 36;
    wr32le(p, 0xFEE00000u);      /* local APIC */
    wr32le(p + 4, 1);            /* PCAT_COMPAT */
    p += 8;

    for (u32 i = 0; i < ncpu; i++) {    /* processor local APIC */
        *p++ = 0; *p++ = 8;
        *p++ = (u8)i;                   /* acpi id */
        *p++ = (u8)i;                   /* apic id */
        wr32le(p, 1);                   /* enabled */
        p += 4;
    }

    *p++ = 1; *p++ = 12;                /* I/O APIC */
    *p++ = 0; *p++ = 0;
    wr32le(p, 0xFEC00000u);
    p += 4;
    wr32le(p, 0);
    p += 4;

    *p++ = 2; *p++ = 10;                /* irq0 -> gsi2 */
    *p++ = 0; *p++ = 0;
    wr32le(p, 2);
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
    wr64le(t + 44, pch_ecam());         /* allocation entry: base */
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
    wr32le(t + 36, *(volatile u32 *)(unsigned long)HPET_BASE);  /* event timer block id */
    t[40] = 0;                          /* GAS: system memory */
    t[41] = 64;                         /* bit width */
    wr64le(t + 44, HPET_BASE);
    fix_csum(t, 56);
    memcpy((void *)(unsigned long)HPET_ADDR, t, 56);
}

/* DSDT: AML and the _CRS field offsets come from tools/mkdsdt.py -> build/dsdt_aml.h
 * (ASL equivalent and layout live in mkdsdt.py). PCI0._CRS windows are patched from board.
 * TODO: no _PRT yet, kernel complains "PCI INT A: no GSI" (ahci still probes) */
static void build_dsdt(void) {
    u8 t[256];
    u32 len = 36 + (u32)sizeof(dsdt_aml);
    u8 *aml = t + 36;

    memset(t, 0, sizeof(t));
    hdr(t, "DSDT", len, 2);
    memcpy(aml, dsdt_aml, sizeof(dsdt_aml));

    /* PCI0._CRS windows come from board */
    wr16le(aml + AML_IO_MIN, (u16)board.pci_io_lo);
    wr16le(aml + AML_IO_MAX, (u16)board.pci_io_hi);
    wr16le(aml + AML_IO_LEN, (u16)(board.pci_io_hi - board.pci_io_lo + 1));
    wr32le(aml + AML_MEM_MIN, board.pci_mem_lo);
    wr32le(aml + AML_MEM_MAX, board.pci_mem_hi);
    wr32le(aml + AML_MEM_LEN, board.pci_mem_hi - board.pci_mem_lo + 1);

    fix_csum(t, len);
    memcpy((void *)(unsigned long)DSDT_ADDR, t, len);
}

static void build_facs(void) {
    u8 t[64];
    memset(t, 0, sizeof(t));
    memcpy(t, "FACS", 4);
    wr32le(t + 4, 64);
    t[32] = 1;                          /* version */
    memcpy((void *)(unsigned long)FACS_ADDR, t, 64);
}

/* GAS: space, bit width, bit offset, access width, address */
static void gas(u8 *p, u8 space, u8 bits, u8 access, u64 addr) {
    p[0] = space;
    p[1] = bits;
    p[2] = 0;
    p[3] = access;
    wr64le(p + 4, addr);
}

static void build_fadt(void) {
    u8 t[244];
    memset(t, 0, sizeof(t));
    hdr(t, "FACP", 244, 4);
    wr32le(t + 36, FACS_ADDR);
    wr32le(t + 40, DSDT_ADDR);
    t[44] = 1;                          /* int_model: multiple APIC */
    t[45] = 1;                          /* preferred_pm_profile */
    wr16le(t + 46, 9);                   /* sci_int */
    wr32le(t + 48, 0);                   /* smi_cmd: 0, SCI_EN is already set */
    wr32le(t + 56, PCH_PMBASE);          /* pm1a_evt_blk */
    wr32le(t + 64, PCH_PMBASE + 4);      /* pm1a_cnt_blk */
    wr32le(t + 76, PCH_PMBASE + 8);      /* pm_tmr_blk */
    wr32le(t + 80, PCH_PMBASE + 0x20);   /* gpe0_blk */
    t[88] = 4;                          /* pm1_evt_len */
    t[89] = 2;                          /* pm1_cnt_len */
    t[91] = 4;                          /* pm_tmr_len */
    t[92] = 16;                         /* gpe0_blk_len */
    wr16le(t + 96, 0xFFF);               /* p_lvl2_lat: no C2 */
    wr16le(t + 98, 0xFFF);               /* p_lvl3_lat: no C3 */
    t[108] = 0x32;                      /* century */
    wr16le(t + 109, 0x0002);             /* iapc_boot_arch: 8042 */
    wr32le(t + 112, 0x84A5u);            /* flags: WBINVD|C1|SLP_BTN|RTC_S4|RST_REG|PLAT_CLK */
    t[116] = 1;                         /* reset_reg: system I/O, 8 bits */
    t[117] = 8;
    wr64le(t + 120, 0xCF9);
    t[128] = 0x06;                      /* reset_value */
    wr64le(t + 132, FACS_ADDR);          /* x_firmware_ctrl */
    wr64le(t + 140, DSDT_ADDR);          /* x_dsdt */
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

    /* RSDT (v1, 32-bit pointers) */
    u8 r[64];
    memset(r, 0, sizeof(r));
    hdr(r, "RSDT", 36 + sizeof(tables), 1);
    for (u32 i = 0; i < 4; i++)
        wr32le(r + 36 + i * 4, tables[i]);
    fix_csum(r, 36 + sizeof(tables));
    memcpy((void *)(unsigned long)RSDT_ADDR, r, 36 + sizeof(tables));

    /* XSDT */
    u8 x[64];
    memset(x, 0, sizeof(x));
    hdr(x, "XSDT", 36 + 4 * 8, 1);
    for (u32 i = 0; i < 4; i++)
        wr64le(x + 36 + i * 8, tables[i]);
    fix_csum(x, 36 + 4 * 8);
    memcpy((void *)(unsigned long)XSDT_ADDR, x, 36 + 4 * 8);

    /* RSDP 2.0 */
    u8 *p = (u8 *)(unsigned long)RSDP_ADDR;
    memset(p, 0, 36);
    memcpy(p, "RSD PTR ", 8);
    memcpy(p + 9, "0xBoot", 6);
    p[15] = 2;                          /* rev 2.0 */
    wr32le(p + 16, RSDT_ADDR);
    wr32le(p + 20, 36);
    wr64le(p + 24, XSDT_ADDR);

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

    const u8 *x = (const u8 *)(unsigned long)rd64le(r + 24);
    if (x[0] != 'X' || x[1] != 'S' || x[2] != 'D' || x[3] != 'T')
        return -3;
    u32 len = rd32le(x + 4);
    if (len < 36 || !sum_zero(x, len))
        return -4;

    u32 n = (len - 36) / 8;
    const u8 *fadt = 0;
    for (u32 i = 0; i < n; i++) {
        u64 ta = rd64le(x + 36 + i * 8);
        const u8 *t = (const u8 *)(unsigned long)ta;
        u32 tl = rd32le(t + 4);
        if (tl < 36 || !sum_zero(t, tl))
            return -5;
        if (rd32le((const u8 *)(unsigned long)RSDT_ADDR + 36 + i * 4) != (u32)ta)
            return -6;
        if (t[0] == 'F' && t[1] == 'A' && t[2] == 'C' && t[3] == 'P')
            fadt = t;
    }
    if (!fadt)
        return -7;

    /* FADT -> DSDT, FACS, reset_reg */
    if (rd32le(fadt + 40) != DSDT_ADDR || rd64le(fadt + 140) != DSDT_ADDR)
        return -8;
    const u8 *d = (const u8 *)(unsigned long)DSDT_ADDR;
    if (d[0] != 'D' || d[1] != 'S' || d[2] != 'D' || d[3] != 'T' ||
        !sum_zero(d, rd32le(d + 4)))
        return -9;
    const u8 *facs = (const u8 *)(unsigned long)rd32le(fadt + 36);
    if (facs[0] != 'F' || facs[1] != 'A' || facs[2] != 'C' || facs[3] != 'S')
        return -10;
    if (rd64le(fadt + 120) != 0xCF9 || fadt[128] != 0x06 || rd32le(fadt + 64) != PCH_PMBASE + 4)
        return -11;

    return (int)n;
}
