/* host-харнесс для test_e820.py: печатает карту e820_ivb(total_mb) */
#include <stdio.h>
#include <stdlib.h>
#include "e820.h"

int main(int argc, char **argv) {
    if (argc != 2)
        return 2;
    struct e820_entry m[16];
    u32 n = e820_ivb(m, 16, (u64)atoi(argv[1]));
    for (u32 i = 0; i < n; i++)
        printf("%llu %llu %u\n", (unsigned long long)m[i].base,
               (unsigned long long)m[i].len, m[i].type);
    printf("top %u\n", e820_top_low(m, n));
    return 0;
}
