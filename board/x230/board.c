/* ThinkPad X230: то, что известно без железа.
 * raminit — шаг 5; раскладка памяти — из лога coreboot (e820_ivb_layout). */
#include "board.h"
#include "pch.h"
#include "smbus.h"
#include "spd.h"

const struct board board = {
    .name = "x230",
    .pci_io_lo = 0x0D00,
    .pci_io_hi = 0xFFFF,
    .pci_mem_lo = 0x80000000,   /* окно PCI: после raminit уточнить от TOLUD */
    .pci_mem_hi = 0xFEBFFFFF,
    .log_flash = 0xBE0000,      /* верхний чип, offset 0x3E0000 */
    .log_map = 0xFFFE0000,
};

static u64 spd_total_mb(void) {
    struct smbus sm;
    u64 total = 0;

    if (smbus_init(&sm))
        return 0;
    for (u32 i = 0; i < 2; i++) {
        u8 raw[128];                    /* декодеру и CRC хватает байт 0..127 */
        struct dimm d;
        if (spd_read(&sm, (u8)(0x50 + i), raw, sizeof(raw)) == 0 &&
            spd_decode(raw, &d) == 0)
            total += d.size_mb;
    }
    return total;
}

int board_init(void) {
    /* raminit уже сделан в x230_pre_main (до main, из CAR): см. x230_car.S */
    pch_hpet_enable();
    pch_pm_init();
    return 0;
}

/* TODO: после первого прогона — TOLUD/TOUUD из регистров MC (e820_ivb пока
 * считает по логу 16G-конфига + сумме SPD) */
int board_e820(struct e820_entry *m, u32 max) {
    return (int)e820_ivb(m, max, spd_total_mb());
}

/* до raminit: низ — 3G (или меньше при малой памяти), stolen/TOLUD и above4G —
 * из e820_ivb_layout; настоящие TOLUD/TOUUD подтвердит инит памяти. */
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
