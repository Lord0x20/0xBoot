#ifndef CB_OPTION_H
#define CB_OPTION_H

#include <types.h>

/* no nvram/flash options: return the default (like empty CMOS in coreboot) */
static inline u32 get_uint_option(const char *name, u32 def) {
    (void)name;
    return def;
}

#endif
