#ifndef CB_OPTION_H
#define CB_OPTION_H

#include <types.h>

/* нет nvram/флеш-опций: отдаём дефолт (как пустой CMOS у coreboot) */
static inline u32 get_uint_option(const char *name, u32 def) {
    (void)name;
    return def;
}

#endif
