#include "dbg.h"
#include "io.h"
#include "spi.h"
#include "log.h"
#include "smbus.h"
#include "dram.h"
#include "memtest.h"
#include "pch.h"
#include "e820.h"
#include "acpi.h"
#include "ahci.h"
#ifdef SELFTEST
#include "selftest.h"
#endif

#ifndef SELFTEST
/* строка ATA identify: пары байт в слове перевёрнуты (старший байт = первый char) */
static void put_id_str(const u8 *id, u32 off, u32 len) {
    char s[40];
    u32 n = 0;

    for (u32 i = 0; i < len; i++) {
        u8 c = id[off + (i ^ 1)];
        s[n++] = (c >= 0x20 && c < 0x7f) ? (char)c : ' ';
    }
    while (n && s[n - 1] == ' ')
        n--;
    for (u32 i = 0; i < n; i++)
        dbg_putc(s[i]);
}

static u32 id_word(const u8 *id, u32 w) {
    return (u32)id[w * 2] | ((u32)id[w * 2 + 1] << 8);
}

static void ahci_report(void) {
    struct ahci a;
    u8 id[512];
    u8 sec[512];

    if (ahci_init(&a)) {
        dbg_puts("ahci: none\n");
        return;
    }
    dbg_puts("ahci: pi=");
    dbg_hex(a.pi);
    dbg_puts(" port=");
    dbg_dec(a.port == 0xFF ? 99 : a.port);
    dbg_puts("\n");

    if (a.port == 0xFF)
        return;
    if (ahci_identify(&a, id) == 0) {
        dbg_puts("ahci: model '");
        put_id_str(id, 54, 20);
        dbg_puts("', ");
        u64 sectors = (u64)id_word(id, 100) |
                      ((u64)id_word(id, 101) << 16) |
                      ((u64)id_word(id, 102) << 32) |
                      ((u64)id_word(id, 103) << 48);
        dbg_dec((u32)(sectors >> 11));
        dbg_puts(" MB\n");
    } else {
        dbg_puts("ahci: identify failed\n");
    }

    if (ahci_read(&a, 0, 1, sec) == 0) {
        dbg_puts("ahci: sector0: ");
        for (u32 i = 0; i < 32 && sec[i]; i++)
            dbg_putc(sec[i] >= 0x20 && sec[i] < 0x7f ? (char)sec[i] : '.');
        dbg_puts("\n");
    } else {
        dbg_puts("ahci: read failed\n");
    }
}
#endif

void main(void) {
    struct spi spi;
    struct smbus sm;
    int have_spi, have_smbus;

    dbg_puts("0xBoot\n");
    dbg_puts("long mode ok\n");

    have_spi = spi_init(&spi) == 0;
    if (have_spi) {
        dbg_puts("spi ok\n");
        breadcrumb(&spi, 0x10);    /* spi живой — метка уйдёт в верхний чип */
    } else {
        dbg_puts("spi: none\n");
    }
    breadcrumb(have_spi ? &spi : 0, 0x20);

    have_smbus = smbus_init(&sm) == 0;
    dbg_puts(have_smbus ? "smbus ok\n" : "smbus: none\n");

#ifdef SELFTEST
    if (have_smbus)
        selftest(&sm);
#else
    if (have_smbus)
        dram_scan(&sm);

    pch_hpet_enable();
    acpi_build();
    int nt = acpi_verify();
    if (nt >= 0) {
        dbg_puts("acpi ok: ");
        dbg_dec((u32)nt);
        dbg_puts(" tables\n");
    } else {
        dbg_puts("acpi FAIL: ");
        dbg_hex((u32)nt);
        dbg_puts("\n");
    }

    struct e820_entry map[8];
    u32 ne = e820_build(map, 8);
    e820_print(map, ne);

    ahci_report();

    if (memtest(0x400000, 0x100000) == 0)
        dbg_puts("memtest ok (4M..5M)\n");
    else
        dbg_puts("memtest FAILED\n");
#endif

    outb(0xF4, 0x10);              /* isa-debug-exit: qemu выйдет с кодом 33 */
    for (;;)
        __asm__ volatile ("cli; hlt");
}
