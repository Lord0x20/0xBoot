#include "dbg.h"
#include "io.h"
#include "spi.h"
#include "log.h"

void main(void) {
    struct spi spi;
    int have_spi;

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

    outb(0xF4, 0x10);              /* isa-debug-exit: qemu выйдет с кодом 33 */
    for (;;)
        __asm__ volatile ("cli; hlt");
}
