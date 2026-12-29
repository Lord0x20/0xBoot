#include "e820.h"
#include "dbg.h"

static u32 add(struct e820_entry *m, u32 n, u32 max, u64 base, u64 len, u32 type) {
    if (n < max) {
        m[n].base = base;
        m[n].len = len;
        m[n].type = type;
        n++;
    }
    return n;
}

u32 e820_build(struct e820_entry *m, u32 max, u32 ram_top, u64 ram_above4g) {
    u32 n = 0;

    n = add(m, n, max, 0, 0x9FC00, E820_USABLE);
    n = add(m, n, max, 0x9FC00, 0x100000 - 0x9FC00, E820_RESERVED);
    if (ram_top > 0x100000) {
        /* 0x3F0000 — наши ACPI-таблицы, отдаём ядру как reserved */
        n = add(m, n, max, 0x100000, 0x3F0000 - 0x100000, E820_USABLE);
        n = add(m, n, max, 0x3F0000, 0x1000, E820_RESERVED);
        n = add(m, n, max, 0x3F1000, (u64)ram_top - 0x3F1000, E820_USABLE);
    }
    if (ram_above4g)
        n = add(m, n, max, 0x100000000ull, ram_above4g, E820_USABLE);
    return n;
}

void e820_print(const struct e820_entry *m, u32 n) {
    for (u32 i = 0; i < n; i++) {
        dbg_puts("e820: ");
        dbg_hex64(m[i].base);
        dbg_puts("-");
        dbg_hex64(m[i].base + m[i].len - 1);
        dbg_puts(m[i].type == E820_USABLE ? " usable\n" : " reserved\n");
    }
}
