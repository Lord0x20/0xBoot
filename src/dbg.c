#include "dbg.h"

/* 0xE9 is the QEMU debugcon, real hardware does not have it */
void dbg_putc(char c) {
    outb(0xE9, (u8)c);
}

void dbg_puts(const char *s) {
    while (*s)
        dbg_putc(*s++);
}

void dbg_hex(u32 v) {
    static const char h[] = "0123456789abcdef";
    for (int i = 28; i >= 0; i -= 4)
        dbg_putc(h[(v >> i) & 0xF]);
}

void dbg_hex64(u64 v) {
    if (v >> 32)
        dbg_hex((u32)(v >> 32));
    dbg_hex((u32)v);
}

void dbg_dec(u32 v) {
    char b[10];
    int i = 0;

    if (!v) {
        dbg_putc('0');
        return;
    }
    while (v) {
        b[i++] = (char)('0' + v % 10);
        v /= 10;
    }
    while (i--)
        dbg_putc(b[i]);
}
