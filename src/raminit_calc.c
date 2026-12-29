/* Перенос чистой математики таймингов MC из coreboot (GPL-2.0-only):
 *   northbridge/intel/sandybridge/raminit_native.c  — normalize_tclk, get_FRQ, get_*,
 *                                                     dram_timing (циклы)
 *   northbridge/intel/sandybridge/raminit_tables.c  — frq_* таблицы
 *   northbridge/intel/sandybridge/raminit_common.h/.c — union tc_*_reg, dram_timing_regs
 */
#include "raminit_calc.h"

#define DIV_ROUND_UP(n, d) (((n) + (d) - 1) / (d))
#define MIN(a, b) ((a) < (b) ? (a) : (b))

/* значения из coreboot include/device/dram/common.h: 1/256 нс */
#define TCK_1200MHZ 212
#define TCK_1100MHZ 232
#define TCK_1066MHZ 240
#define TCK_1000MHZ 256
#define TCK_933MHZ  274
#define TCK_900MHZ  284
#define TCK_800MHZ  320
#define TCK_700MHZ  365
#define TCK_666MHZ  384
#define TCK_533MHZ  480
#define TCK_400MHZ  640

#define MIN_CAS 4
#define MAX_CAS 18
#define TDLLK   512

/* raminit_tables.c: [0] = опора 133 МГц (FRQ 3..10), [1] = 100 МГц (FRQ 7..12) */
static const u32 frq_refi[2][8] = {
    { 3120, 4160, 5200, 6240, 7280, 8320, 9360, 10400 },
    { 5460, 6240, 7020, 7800, 8580, 9360, 0, 0 },
};
static const u8 frq_xs[2][8] = {
    { 4, 6, 7, 8, 10, 11, 12, 14 },
    { 7, 8, 9, 10, 11, 12, 0, 0 },
};
static const u8 frq_mod[2][8] = {
    { 12, 12, 12, 12, 15, 16, 18, 20 },
    { 12, 12, 14, 15, 17, 18, 0, 0 },
};
static const u8 frq_wlo[2][8] = {
    { 4, 5, 6, 6, 8, 8, 9, 10 },
    { 6, 6, 7, 8, 9, 9, 0, 0 },
};
static const u8 frq_cke[2][8] = {
    { 3, 3, 4, 4, 5, 6, 6, 7 },
    { 4, 4, 5, 5, 6, 6, 0, 0 },
};
static const u8 frq_xpdll[2][8] = {
    { 10, 13, 16, 20, 23, 26, 29, 32 },
    { 17, 20, 22, 24, 27, 32, 0, 0 },
};
static const u8 frq_xp[2][8] = {
    { 3, 4, 4, 5, 6, 7, 8, 8 },
    { 5, 5, 6, 6, 7, 8, 0, 0 },
};
static const u8 frq_aonpd[2][8] = {
    { 4, 5, 6, 8, 8, 10, 11, 12 },
    { 6, 8, 8, 9, 10, 11, 0, 0 },
};

static u32 clamp_u32(u32 lo, u32 v, u32 hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

static u8 get_cwl(u32 tck) {
    switch (tck) {
    case TCK_1200MHZ:
    case TCK_1100MHZ:
        return 11;
    case TCK_1066MHZ:
    case TCK_1000MHZ:
        return 10;
    case TCK_933MHZ:
    case TCK_900MHZ:
        return 9;
    case TCK_800MHZ:
    case TCK_700MHZ:
        return 8;
    case TCK_666MHZ:
        return 7;
    case TCK_533MHZ:
        return 6;
    default:
        return 5;
    }
}

/* coreboot normalize_tclk: подтянуть такт к ближайшей стандартной частоте сверху
 * и выбрать опору MPLL. поддержку 100 МГц считаем всегда есть (на наших платах — да). */
static int normalize_tck(struct ram_calc *c) {
    u32 t = c->tck;

    if (t <= TCK_1200MHZ) { c->tck = TCK_1200MHZ; c->base_freq = 133; }
    else if (t <= TCK_1100MHZ) { c->tck = TCK_1100MHZ; c->base_freq = 100; }
    else if (t <= TCK_1066MHZ) { c->tck = TCK_1066MHZ; c->base_freq = 133; }
    else if (t <= TCK_1000MHZ) { c->tck = TCK_1000MHZ; c->base_freq = 100; }
    else if (t <= TCK_933MHZ) { c->tck = TCK_933MHZ; c->base_freq = 133; }
    else if (t <= TCK_900MHZ) { c->tck = TCK_900MHZ; c->base_freq = 100; }
    else if (t <= TCK_800MHZ) { c->tck = TCK_800MHZ; c->base_freq = 133; }
    else if (t <= TCK_700MHZ) { c->tck = TCK_700MHZ; c->base_freq = 100; }
    else if (t <= TCK_666MHZ) { c->tck = TCK_666MHZ; c->base_freq = 133; }
    else if (t <= TCK_533MHZ) { c->tck = TCK_533MHZ; c->base_freq = 133; }
    else if (t <= TCK_400MHZ) { c->tck = TCK_400MHZ; c->base_freq = 133; }
    else { c->tck = 0; return -1; }
    return 0;
}

static int get_frq(struct ram_calc *c) {
    u32 frq = 256000 / (c->tck * c->base_freq);

    if (c->ivy) {
        if (c->base_freq == 133)
            c->frq = clamp_u32(3, frq, 10);
        else
            c->frq = clamp_u32(7, frq, 12);
    } else {
        if (c->base_freq != 133)
            return -1;
        c->frq = clamp_u32(3, frq, 8);
    }
    return 0;
}

/* coreboot find_cas_tck: CAS = ceil(tAA/tCK), ищем поддерживаемую в cas_supported;
 * не нашли — tCK++ и нормализуем заново (медленнее), пока не влезет. */
static int pick_cas_tck(struct ram_calc *c) {
    for (;;) {
        if (normalize_tck(c))
            return -1;
        u32 val = DIV_ROUND_UP(c->taa_in, c->tck);
        if (val < MIN_CAS)
            val = MIN_CAS;
        for (; val <= MAX_CAS; val++) {
            if (c->cas_supported & (1u << (val - MIN_CAS)))
                break;
        }
        if (val <= MAX_CAS) {
            c->cas = (u8)val;
            return 0;
        }
        c->tck++;
    }
}

void ram_calc_init(struct ram_calc *c, const struct dimm *d, u8 ivy, u32 tck) {
    c->ivy = ivy;
    c->tck = tck;
    c->cas_supported = d->cas;
    c->taa_in = d->taa;
    c->trcd_in = d->trcd;
    c->trp_in = d->trp;
    c->tras_in = d->tras;
    c->twr_in = d->twr;
    c->tfaw_in = d->tfaw;
    c->trrd_in = d->trrd;
    c->trtp_in = d->trtp;
    c->twtr_in = d->twtr;
    c->trfc_in = d->trfc;
}

u32 ram_tck_for_mts(u32 mts) {
    return 256000 / (mts / 2);
}

int ram_calc_timings(struct ram_calc *c) {
    if (!c->tck)
        return -1;
    if (pick_cas_tck(c))
        return -1;
    if (get_frq(c))
        return -1;

    /* dram_timing(): циклы */
    c->cwl = get_cwl(c->tck);
    c->trcd = DIV_ROUND_UP(c->trcd_in, c->tck);
    c->trp = DIV_ROUND_UP(c->trp_in, c->tck);
    c->tras = DIV_ROUND_UP(c->tras_in, c->tck);
    c->twr = DIV_ROUND_UP(c->twr_in, c->tck);
    c->tfaw = DIV_ROUND_UP(c->tfaw_in, c->tck);
    c->trrd = DIV_ROUND_UP(c->trrd_in, c->tck);
    c->trtp = DIV_ROUND_UP(c->trtp_in, c->tck);
    c->twtr = DIV_ROUND_UP(c->twtr_in, c->tck);
    c->trfc = DIV_ROUND_UP(c->trfc_in, c->tck);

    /* таблицы по (опора, FRQ) */
    int b = (c->base_freq == 100);
    int idx = b ? (int)c->frq - 7 : (int)c->frq - 3;
    if (idx < 0 || idx > 7)
        return -1;
    c->trefi = frq_refi[b][idx];
    c->txsoffset = frq_xs[b][idx];
    c->tmod = frq_mod[b][idx];
    c->twlo = frq_wlo[b][idx];
    c->tcke = frq_cke[b][idx];
    c->txpdll = frq_xpdll[b][idx];
    c->txp = frq_xp[b][idx];
    c->taonpd = frq_aonpd[b][idx];

    /* tREFIx9: min(8.9*tREFI, tRASmax=70us) / 1024 */
    u32 v32 = MIN((c->trefi * 89) / 10, (70000u << 8) / c->tck);
    c->trefi_x9 = v32 / 1024;

    /* dram_timing_regs(): сырые значения, битовые поля как в union tc_*_reg */
    c->reg_dbp = (c->trcd & 0xF) | ((c->trp & 0xF) << 4) |
                 ((u32)(c->cas & 0xF) << 8) | ((u32)(c->cwl & 0xF) << 12) |
                 ((c->tras & 0xFF) << 16);
    c->reg_rap = (c->trrd & 0xF) | ((c->trtp & 0xF) << 4) |
                 ((c->tcke & 0xF) << 8) | ((c->twtr & 0xF) << 12) |
                 ((c->tfaw & 0xFF) << 16) | ((c->twr & 0x1F) << 24) |
                 (3u << 30);                        /* tCMD = 3 */
    c->reg_othp = MIN(c->txpdll, 31) | (MIN(c->txp, 7) << 5) |
                  ((c->taonpd & 0xF) << 8) | (1u << 12) | (1u << 14);
    c->reg_dtp = (c->txp >= 8 ? 1u << 12 : 0) | (c->txpdll >= 32 ? 1u << 13 : 0);
    c->reg_rftp = (c->trefi & 0xFFFF) | ((c->trfc & 0x1FF) << 16) |
                  ((c->trefi_x9 & 0x7F) << 25);
    c->reg_srftp = TDLLK | ((c->txsoffset & 0xF) << 12) |
                   (((TDLLK - c->txsoffset) & 0x3FF) << 16) |
                   (((c->tmod - 8) & 0xF) << 28);

    return 0;
}
