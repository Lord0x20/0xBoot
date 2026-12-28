#include "dbg.h"
#include "io.h"
#include "spi.h"
#include "log.h"
#include "smbus.h"
#include "dram.h"
#include "memtest.h"
#ifdef SELFTEST
#include "selftest.h"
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
    if (memtest(0x400000, 0x100000) == 0)
        dbg_puts("memtest ok (4M..5M)\n");
    else
        dbg_puts("memtest FAILED\n");
#endif

    outb(0xF4, 0x10);              /* isa-debug-exit: qemu выйдет с кодом 33 */
    for (;;)
        __asm__ volatile ("cli; hlt");
}
