#ifndef AHCI_H
#define AHCI_H

#include "io.h"

struct ahci {
    volatile u8 *bar;       /* ABAR */
    u32 pi;                 /* implemented ports */
    u8 port;                /* порт с диском, 0xFF если нет */
};

int ahci_init(struct ahci *a);
int ahci_identify(struct ahci *a, u8 *buf);                 /* 512 байт */
int ahci_read(struct ahci *a, u64 lba, u32 count, void *buf);

#endif
