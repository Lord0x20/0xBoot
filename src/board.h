#ifndef BOARD_H
#define BOARD_H

#include "io.h"
#include "e820.h"

/* всё, что отличает одну плату от другой; ядро (src/) знает только это */
struct board {
    const char *name;
    /* окна PCI0._CRS: io и память под PCI MMIO */
    u32 pci_io_lo, pci_io_hi;
    u32 pci_mem_lo, pci_mem_hi;
    /* breadcrumb-лог: flash-адрес и его маппинг; 0 = лога нет */
    u32 log_flash;
    u32 log_map;
};

extern const struct board board;

int  board_init(void);        /* PCH-минимум после main: HPET, PM (raminit — до main, в board/<name>) */
int  board_e820(struct e820_entry *m, u32 max);
u32  board_ram_top(void);     /* RAM ниже 4G (куда класть initrd/ядро) */
u64  board_ram_above4g(void); /* RAM выше 4G */

#endif
