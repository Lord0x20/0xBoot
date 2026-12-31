#include "e820.h"
#include "dbg.h"

u32 e820_add(struct e820_entry *m, u32 n, u32 max, u64 base, u64 len, u32 type) {
    if (n < max && len) {
        m[n].base = base;
        m[n].len = len;
        m[n].type = type;
        n++;
    }
    return n;
}

u32 e820_low(struct e820_entry *m, u32 max) {
    u32 n = 0;

    n = e820_add(m, n, max, 0, 0x9FC00, E820_USABLE);
    n = e820_add(m, n, max, 0x9FC00, 0x100000 - 0x9FC00, E820_RESERVED);
    n = e820_add(m, n, max, 0x100000, 0x3F0000 - 0x100000, E820_USABLE);
    /* 0x3F0000 holds our ACPI tables, hand it to the kernel as reserved */
    n = e820_add(m, n, max, 0x3F0000, 0x1000, E820_RESERVED);
    return n;
}

u32 e820_flat(struct e820_entry *m, u32 max, u32 ram_top, u64 ram_above4g) {
    u32 n = e820_low(m, max);

    if (ram_top > 0x3F1000)
        n = e820_add(m, n, max, 0x3F1000, (u64)ram_top - 0x3F1000, E820_USABLE);
    if (ram_above4g)
        n = e820_add(m, n, max, 0x100000000ull, ram_above4g, E820_USABLE);
    return n;
}

/* numbers from the coreboot log on 2x8GB (i5-3360M): below 3072M, above 13238M,
 * TOLUD 0xc2a00000, reserved 0xc0000000..0xc29fffff (TSEG+GTT+UMA), ME UMA 32M. */
#define IVB_STOLEN   (42ull << 20)
#define IVB_ME_UMA   (32ull << 20)
#define IVB_LOW_MAX  0xc0000000ull

void e820_ivb_layout(u64 total_mb, struct ivb_mem *mm) {
    u64 total = total_mb << 20;

    if (total <= IVB_LOW_MAX + IVB_STOLEN + IVB_ME_UMA) {
        mm->usable_low_end = total > IVB_STOLEN ? total - IVB_STOLEN : 0;
        mm->stolen = mm->usable_low_end ? IVB_STOLEN : 0;
        mm->above4g = 0;
    } else {
        mm->usable_low_end = IVB_LOW_MAX;
        mm->stolen = IVB_STOLEN;
        mm->above4g = total - IVB_LOW_MAX - IVB_STOLEN - IVB_ME_UMA;
    }
}

u32 e820_ivb(struct e820_entry *m, u32 max, u64 total_mb) {
    struct ivb_mem mm;
    u32 n;

    e820_ivb_layout(total_mb, &mm);
    n = e820_low(m, max);
    if (mm.usable_low_end > 0x3F1000)
        n = e820_add(m, n, max, 0x3F1000, mm.usable_low_end - 0x3F1000, E820_USABLE);
    n = e820_add(m, n, max, mm.usable_low_end, mm.stolen, E820_RESERVED);
    if (mm.above4g)
        n = e820_add(m, n, max, 0x100000000ull, mm.above4g, E820_USABLE);
    return n;
}

u32 e820_top_low(const struct e820_entry *m, u32 n) {
    u32 top = 0;

    for (u32 i = 0; i < n; i++) {
        if (m[i].type != E820_USABLE || m[i].base >= 0x100000000ull)
            continue;
        u64 end = m[i].base + m[i].len;
        if (end > 0xFFFFFFFFull)
            end = 0xFFFFFFFFull;
        if (end > top)
            top = (u32)end;
    }
    return top;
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
