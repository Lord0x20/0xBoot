#ifndef E820_H
#define E820_H

#include "io.h"

struct e820_entry {
    u64 base;
    u64 len;
    u32 type;
};

#define E820_USABLE   1
#define E820_RESERVED 2

u32 e820_add(struct e820_entry *m, u32 n, u32 max, u64 base, u64 len, u32 type);

/* low memory 0..0x3F1000: 0..639K, 640K..1M reserved, 1M..0x3F0000, our ACPI tables */
u32 e820_low(struct e820_entry *m, u32 max);

/* flat map (q35): low + 1M..ram_top, + above4g */
u32 e820_flat(struct e820_entry *m, u32 max, u32 ram_top, u64 ram_above4g);

/* Ivy Bridge layout (7-series): 3G low, stolen 42M (TSEG 8 + GTT 2 + UMA 32),
 * 32M ME UMA, the rest above 4G. matches the coreboot 2x8GB log. */
struct ivb_mem {
    u64 usable_low_end;
    u64 stolen;
    u64 above4g;
};

void e820_ivb_layout(u64 total_mb, struct ivb_mem *mm);
u32  e820_ivb(struct e820_entry *m, u32 max, u64 total_mb);

/* end of the last usable region below 4G (main uses it to place initrd) */
u32 e820_top_low(const struct e820_entry *m, u32 n);

void e820_print(const struct e820_entry *m, u32 n);

#endif
