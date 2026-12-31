#ifndef BOARD_H
#define BOARD_H

#include "io.h"
#include "e820.h"

/* everything that differs between boards; the core (src/) knows only this */
struct board {
    const char *name;
    /* PCI0._CRS windows: io and PCI MMIO */
    u32 pci_io_lo, pci_io_hi;
    u32 pci_mem_lo, pci_mem_hi;
    /* breadcrumb log: flash address and its mapping; 0 = none */
    u32 log_flash;
    u32 log_map;
};

extern const struct board board;

int  board_init(void);        /* PCH minimum after main: HPET, PM (raminit runs before main, in board/<name>) */
int  board_e820(struct e820_entry *m, u32 max);
u32  board_ram_top(void);     /* RAM below 4G (where initrd/kernel go) */
u64  board_ram_above4g(void); /* RAM above 4G */

#endif
