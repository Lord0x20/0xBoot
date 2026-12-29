#include "util.h"

void *memset(void *p, int c, size_t n) {
    u8 *d = p;
    while (n--)
        *d++ = (u8)c;
    return p;
}

void *memcpy(void *d, const void *s, size_t n) {
    u8 *dd = d;
    const u8 *ss = s;
    while (n--)
        *dd++ = *ss++;
    return d;
}
