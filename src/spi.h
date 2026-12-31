#ifndef SPI_H
#define SPI_H

#include "io.h"

/* all state sits in a struct on the stack: no globals before DRAM init,
 * .data/.bss are in the ROM mapping here and can't be written */
struct spi {
    volatile u8 *bar;       /* SPIBAR */
    u32 size;               /* flash size from the descriptor */
};

int spi_init(struct spi *s);
int spi_read(struct spi *s, u32 addr, void *buf, u32 len);
int spi_write(struct spi *s, u32 addr, const void *buf, u32 len);
int spi_erase_4k(struct spi *s, u32 addr);

#endif
