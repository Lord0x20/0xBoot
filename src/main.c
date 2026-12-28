#include "io.h"

/* 0xE9 — debugcon QEMU, на железке его нет (там будет breadcrumb в spi) */
static void dbg_putc(char c) {
    outb(0xE9, (u8)c);
}

static void dbg_puts(const char *s) {
    while (*s)
        dbg_putc(*s++);
}

void main(void) {
    dbg_puts("0xBoot\n");
    dbg_puts("long mode ok\n");

    outb(0xF4, 0x10);           /* isa-debug-exit: qemu выйдет с кодом 33 */
    for (;;)
        __asm__ volatile ("cli; hlt");
}
