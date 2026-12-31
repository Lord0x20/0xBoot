#ifndef RAMINIT_CALC_H
#define RAMINIT_CALC_H

#include "io.h"
#include "spd.h"

/* Memory controller timing register model (Sandy/Ivy Bridge).
 * Pure math ported from coreboot (GPL-2.0-only):
 *   raminit_native.c (normalize_tclk, get_*, dram_timing),
 *   raminit_tables.c (frq_*), raminit_common.h/.c (union tc_*_reg, dram_timing_regs).
 * No MCHBAR here: we compute values, raminit writes them.
 */
struct ram_calc {
    u8  ivy;                /* 1 = Ivy Bridge, 0 = Sandy Bridge */
    u32 tck;                /* DRAM clock, 1/256 ns (320 = DDR3-1600) */
    u16 cas_supported;      /* SPD bitmap: CL4 = bit0 */

    /* SPD timings, 1/256 ns */
    u32 taa_in, trcd_in, trp_in, tras_in, twr_in, tfaw_in;
    u32 trrd_in, trtp_in, twtr_in, trfc_in;

    /* chosen/computed */
    u32 base_freq, frq;     /* MPLL reference (100/133 MHz), multiplier */
    u8  cas, cwl;
    u32 trcd, trp, tras, twr, tfaw, trrd, trtp, twtr, trfc;    /* cycles */

    /* from the frequency tables */
    u32 trefi, tmod, txsoffset, twlo, tcke, txpdll, txp, taonpd;
    u32 trefi_x9;

    /* raw register values */
    u32 reg_dbp, reg_rap, reg_othp, reg_dtp, reg_rftp, reg_srftp;
};

void ram_calc_init(struct ram_calc *c, const struct dimm *d, u8 ivy, u32 tck);
int  ram_calc_timings(struct ram_calc *c);   /* 0 ok, -1 no frequency/CAS */
u32  ram_tck_for_mts(u32 mts);               /* 1600 MT/s -> 320 (1/256 ns) */

#endif
