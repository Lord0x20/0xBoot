#ifndef SPD_H
#define SPD_H

#include "io.h"
#include "smbus.h"

/* DDR3 SPD (JEDEC 21-C Annex K), только то, что нужно для плана.
 * тайминги как в coreboot: 1/256 нс */
struct dimm {
    u8  module;         /* spd[3] & 0xf: 1 rdimm, 2 udimm, 3 so-dimm */
    u8  ranks;
    u8  width;          /* чип: 4/8/16 бит */
    u8  bus;            /* шина модуля: 64 */
    u8  row_bits, col_bits;
    u16 cas;            /* CL4 = bit 0 */
    u32 size_mb;
    u32 tck, taa, trcd, trp, tras, trc, trfc, twr, trrd, twtr, trtp, tfaw;
};

u16 spd_crc16(const u8 *p, u32 n);
int spd_read(struct smbus *s, u8 addr, u8 *buf, u32 len);
int spd_decode(const u8 *spd, struct dimm *d);   /* 0 ok, -1 не ddr3, -2 crc, -3 пустой MTB */

#endif
