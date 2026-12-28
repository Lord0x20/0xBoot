/* ACPI: RSDP + RSDT + XSDT + MADT + MCFG + HPET в фикс. области RAM 0x3F0000.
 * FADT/DSDT — позже (шаг 6); для шага 4 довольно топологии CPU/IOAPIC/PCIe/HPET.
 * структуры — ACPI 6.x, таблицы пишутся байтами (без выравнивания/packed-сюрпризов).
 */
#include "acpi.h"
#include "dbg.h"
#include "pch.h"
#include "util.h"

#define ACPI_MEM   0x3F0000ul
#define RSDP_ADDR  (ACPI_MEM + 0x000)
#define RSDT_ADDR  (ACPI_MEM + 0x100)
#define XSDT_ADDR  (ACPI_MEM + 0x200)
#define MADT_ADDR  (ACPI_MEM + 0x400)
#define MCFG_ADDR  (ACPI_MEM + 0x600)
#define HPET_ADDR  (ACPI_MEM + 0x700)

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
    t[52] = 0;                          /* seg */
    t[53] = 0;                          /* bus start */
    t[54] = 0xFF;                       /* bus end */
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
    t[42] = 0;
    t[43] = 0;
    put64(t + 44, HPET_BASE);
    fix_csum(t, 56);
    memcpy((void *)(unsigned long)HPET_ADDR, t, 56);
}

void acpi_build(void) {
    build_madt();
    build_mcfg();
    build_hpet();

    static const u32 tables[3] = { MADT_ADDR, MCFG_ADDR, HPET_ADDR };

    /* RSDT (v1, 32-битные указатели) */
    u8 r[64];
    memset(r, 0, sizeof(r));
    hdr(r, "RSDT", 36 + sizeof(tables), 1);
    for (u32 i = 0; i < 3; i++)
        put32(r + 36 + i * 4, tables[i]);
    fix_csum(r, 36 + sizeof(tables));
    memcpy((void *)(unsigned long)RSDT_ADDR, r, 36 + sizeof(tables));

    /* XSDT */
    u8 x[64];
    memset(x, 0, sizeof(x));
    hdr(x, "XSDT", 36 + 3 * 8, 1);
    for (u32 i = 0; i < 3; i++)
        put64(x + 36 + i * 8, tables[i]);
    fix_csum(x, 36 + 3 * 8);
    memcpy((void *)(unsigned long)XSDT_ADDR, x, 36 + 3 * 8);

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
    for (u32 i = 0; i < n; i++) {
        u64 ta = get64(x + 36 + i * 8);
        const u8 *t = (const u8 *)(unsigned long)ta;
        u32 tl = get32(t + 4);
        if (tl < 36 || !sum_zero(t, tl))
            return -5;
        if (get32((const u8 *)(unsigned long)RSDT_ADDR + 36 + i * 4) != (u32)ta)
            return -6;
    }
    return (int)n;
}
