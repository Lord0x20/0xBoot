#include "memtest.h"

int memtest(u32 start, u32 len) {
    static const u32 pat[] = {
        0x00000000, 0xFFFFFFFF, 0x55555555, 0xAAAAAAAA,
        0x01010101, 0x80808080,
    };
    volatile u32 *p = (volatile u32 *)(unsigned long)start;
    u32 n = len / 4;

    for (u32 k = 0; k < sizeof(pat) / sizeof(pat[0]); k++) {
        for (u32 i = 0; i < n; i++)
            p[i] = pat[k];
        for (u32 i = 0; i < n; i++)
            if (p[i] != pat[k])
                return (int)k + 1;
    }

    for (u32 i = 0; i < n; i++)
        p[i] = start + i * 4;
    for (u32 i = 0; i < n; i++)
        if (p[i] != start + i * 4)
            return 100;

    return 0;
}
