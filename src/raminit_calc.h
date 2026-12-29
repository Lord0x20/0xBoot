#ifndef RAMINIT_CALC_H
#define RAMINIT_CALC_H

#include "io.h"
#include "spd.h"

/* Регистровая модель таймингов memory controller (Sandy/Ivy Bridge).
 * Перенос чистой математики из coreboot (GPL-2.0-only):
 *   raminit_native.c (normalize_tclk, get_*, dram_timing),
 *   raminit_tables.c (frq_*), raminit_common.h/.c (union tc_*_reg, dram_timing_regs).
 * Без MCHBAR: считаем значения, писать их будет raminit.
 */
struct ram_calc {
    u8  ivy;                /* 1 = Ivy Bridge, 0 = Sandy Bridge */
    u32 tck;                /* такт DRAM, 1/256 нс (320 = DDR3-1600) */
    u16 cas_supported;      /* битмап SPD: CL4 = bit0 */

    /* SPD-тайминги, 1/256 нс */
    u32 taa_in, trcd_in, trp_in, tras_in, twr_in, tfaw_in;
    u32 trrd_in, trtp_in, twtr_in, trfc_in;

    /* выбрано/посчитано */
    u32 base_freq, frq;     /* опора MPLL (100/133 МГц), множитель */
    u8  cas, cwl;
    u32 trcd, trp, tras, twr, tfaw, trrd, trtp, twtr, trfc;    /* циклы */

    /* из таблиц по частоте */
    u32 trefi, tmod, txsoffset, twlo, tcke, txpdll, txp, taonpd;
    u32 trefi_x9;

    /* сырые значения регистров */
    u32 reg_dbp, reg_rap, reg_othp, reg_dtp, reg_rftp, reg_srftp;
};

void ram_calc_init(struct ram_calc *c, const struct dimm *d, u8 ivy, u32 tck);
int  ram_calc_timings(struct ram_calc *c);   /* 0 ok, -1 нет частоты/CAS */
u32  ram_tck_for_mts(u32 mts);               /* 1600 MT/s -> 320 (1/256 нс) */

#endif
