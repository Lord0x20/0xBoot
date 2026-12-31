#ifndef AHCI_H
#define AHCI_H

#include "io.h"

struct ahci {
    volatile u8 *bar;       /* ABAR */
    u32 pi;                 /* implemented ports */
    u8 port;                /* port with a disk, 0xFF if none */
};

int ahci_init(struct ahci *a);
int ahci_identify(struct ahci *a, u8 *buf);                 /* 512 bytes */
int ahci_read(struct ahci *a, u64 lba, u32 count, void *buf);

#endif
