#ifndef CB_CONSOLE_H
#define CB_CONSOLE_H

#include <commonlib/helpers.h>

/* no coreboot logging: printk/printram are no-ops, our output goes through dbg */
#define BIOS_EMERG   0
#define BIOS_ALERT   1
#define BIOS_CRIT    2
#define BIOS_ERR     3
#define BIOS_WARNING 4
#define BIOS_NOTICE  5
#define BIOS_INFO    6
#define BIOS_DEBUG   7
#define BIOS_SPEW    8

#define printk(...) do { } while (0)

#endif
