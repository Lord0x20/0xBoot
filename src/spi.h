#ifndef SPI_H
#define SPI_H

#include "io.h"

/* всё состояние — в структуре на стеке: глобалов до DRAM init нет,
 * .data/.bss тут лежат в ROM-маппинге и писать туда нельзя */
struct spi {
    volatile u8 *bar;       /* SPIBAR */
    u32 size;               /* размер флеша по дескриптору */
};

int spi_init(struct spi *s);
int spi_read(struct spi *s, u32 addr, void *buf, u32 len);
int spi_write(struct spi *s, u32 addr, const void *buf, u32 len);
int spi_erase_4k(struct spi *s, u32 addr);

#endif
