/* ThinkPad X230: what is known without the board.
 * raminit is step 5; memory layout comes from the coreboot log (e820_ivb_layout). */
#include "board.h"
#include "pch.h"
#include "smbus.h"
#include "spd.h"

const struct board board = {
    .name = "x230",
    .pci_io_lo = 0x0D00,
    .pci_io_hi = 0xFFFF,
    .pci_mem_lo = 0x80000000,   /* PCI window: refine from TOLUD after raminit */
    .pci_mem_hi = 0xFEBFFFFF,
    .log_flash = 0xBE0000,      /* top chip, offset 0x3E0000 */
    .log_map = 0xFFFE0000,
};

static u64 spd_total_mb(void) {
    struct smbus sm;
    u64 total = 0;

    if (smbus_init(&sm))
        return 0;
    for (u32 i = 0; i < 2; i++) {
        u8 raw[128];                    /* decoder and CRC only need bytes 0..127 */
        struct dimm d;
        if (spd_read(&sm, (u8)(0x50 + i), raw, sizeof(raw)) == 0 &&
            spd_decode(raw, &d) == 0)
            total += d.size_mb;
    }
    return total;
}

int board_init(void) {
    /* raminit already ran in board_pre_main (before main, from CAR): see x230_car.S */
    pch_hpet_enable();
    pch_pm_init();
    return 0;
}

/* TODO: after the first run get TOLUD/TOUUD from the MC registers (e820_ivb still
 * uses the 16G config log + the SPD sum) */
int board_e820(struct e820_entry *m, u32 max) {
    return (int)e820_ivb(m, max, spd_total_mb());
}

/* before raminit: low end is 3G (less with small memory), stolen/TOLUD and above4G
 * come from e820_ivb_layout; real TOLUD/TOUUD will be confirmed by raminit. */
u32 board_ram_top(void) {
    struct ivb_mem mm;
    e820_ivb_layout(spd_total_mb(), &mm);
    return (u32)mm.usable_low_end;
}

u64 board_ram_above4g(void) {
    struct ivb_mem mm;
    e820_ivb_layout(spd_total_mb(), &mm);
    return mm.above4g;
}
