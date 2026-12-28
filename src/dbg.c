#include "dbg.h"

/* 0xE9 — debugcon QEMU, на железке его нет */
static void putc_(char c) {
    outb(0xE9, (u8)c);
}

void dbg_puts(const char *s) {
    while (*s)
        putc_(*s++);
}

void dbg_hex(u32 v) {
    static const char h[] = "0123456789abcdef";
    for (int i = 28; i >= 0; i -= 4)
        putc_(h[(v >> i) & 0xF]);
}
