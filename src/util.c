#include "util.h"

void *memset(void *p, int c, size_t n) {
    u8 *d = p;
    while (n--)
        *d++ = (u8)c;
    return p;
}

/* ERMS (Ivy Bridge) / qemu: побайтовый цикл gcc тут не разворачивает */
void *memcpy(void *d, const void *s, size_t n) {
    void *r = d;
    __asm__ volatile ("rep movsb" : "+D"(d), "+S"(s), "+c"(n) : : "memory");
    return r;
}

int streq(const char *a, const char *b) {
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}

void halt(void) {
    for (;;)
        __asm__ volatile ("cli; hlt");
}
