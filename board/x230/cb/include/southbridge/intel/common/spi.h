#ifndef CB_SB_SPI_H
#define CB_SB_SPI_H

#include <types.h>

/* type from bd82x6x/chip.h; unused in the port (the config is zero) */
struct intel_swseq_spi_config {
    u8 opprefixes[2];
    struct { u8 op; u8 type; } ops[8];
};

#endif
