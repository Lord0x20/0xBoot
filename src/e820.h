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

u32 e820_ram_top(void);         /* RAM ниже 4G по CMOS (Bochs/QEMU layout) */
u64 e820_ram_above4g(void);
u32 e820_build(struct e820_entry *m, u32 max);
void e820_print(const struct e820_entry *m, u32 n);

#endif
