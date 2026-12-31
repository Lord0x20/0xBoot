/* DDR3 SPD decoder per JEDEC 21-C Annex K.
 * offsets and formulas checked against coreboot device/dram/ddr3.c (GPL-2.0-or-later)
 */
#include "spd.h"

u16 spd_crc16(const u8 *p, u32 n) {
    u16 crc = 0;
    while (n--) {
        crc ^= (u16)((u16)*p++ << 8);
        for (int i = 0; i < 8; i++)
            crc = (crc & 0x8000) ? (u16)((crc << 1) ^ 0x1021) : (u16)(crc << 1);
    }
    return crc;
}

int spd_read(struct smbus *s, u8 addr, u8 *buf, u32 len) {
    for (u32 i = 0; i < len; i++) {
        int v = smbus_read_byte(s, addr, (u8)i);
        if (v < 0)
            return -1;
        buf[i] = (u8)v;
    }
    return 0;
}

static s32 ftb_adj(u8 raw, u32 ftb) {
    return ((s32)(s8)raw * (s32)ftb - 500) / 1000;
}

int spd_decode(const u8 *spd, struct dimm *d) {
    if (spd[2] != 0x0b)
        return -1;

    /* crc covers 126 bytes, or 117 when bit 7 in spd[0] is set */
    u32 n = (spd[0] & 0x80) ? 117 : 126;
    if (spd_crc16(spd, n) != (u16)((spd[127] << 8) | spd[126]))
        return -2;

    if (!spd[11])
        return -3;                  /* MTB divisor 0 */
    u32 mtb = ((u32)spd[10] << 8) / spd[11];

    d->module = spd[3] & 0x0f;
    d->ranks = (u8)(((spd[7] >> 3) & 7) + 1);
    d->width = (u8)(4 << (spd[7] & 7));
    d->bus = (u8)(8 << (spd[8] & 7));
    d->row_bits = (u8)(((spd[5] >> 3) & 7) + 12);
    d->col_bits = (u8)((spd[5] & 7) + 9);

    u32 cap = (spd[4] & 0x0f) + 5;      /* 256 Mb << N */
    d->size_mb = ((1u << cap) * d->bus * d->ranks) / d->width;

    d->cas = (u16)((spd[15] << 8) | spd[14]);
    d->tck = spd[12] * mtb;
    d->taa = spd[16] * mtb;
    d->twr = spd[17] * mtb;
    d->trcd = spd[18] * mtb;
    d->trrd = spd[19] * mtb;
    d->trp = spd[20] * mtb;
    d->tras = (((spd[21] & 0x0f) << 8) + spd[22]) * mtb;
    d->trc = (((spd[21] & 0xf0) << 4) + spd[23]) * mtb;
    d->trfc = ((spd[25] << 8) + spd[24]) * mtb;
    d->twtr = spd[26] * mtb;
    d->trtp = spd[27] * mtb;
    d->tfaw = (((spd[28] & 0x0f) << 8) + spd[29]) * mtb;

    /* fine timebase correction, SPD rev >= 1.1 */
    if (spd[1] >= 0x11 && (spd[9] & 0x0f)) {
        u32 ftb = (((u16)spd[9] & 0xf0) << 4) / (spd[9] & 0x0f);
        d->tck = (u32)((s32)d->tck + ftb_adj(spd[34], ftb));
        d->taa = (u32)((s32)d->taa + ftb_adj(spd[35], ftb));
        d->trcd = (u32)((s32)d->trcd + ftb_adj(spd[36], ftb));
        d->trp = (u32)((s32)d->trp + ftb_adj(spd[37], ftb));
        d->trc = (u32)((s32)d->trc + ftb_adj(spd[38], ftb));
    }

    return 0;
}
