/* ThinkPad X230: то, что известно без железа.
 * raminit/TOLUD — шаги 4-5; здесь честная оценка по SPD. */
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

int board_init(void) {
    pch_hpet_enable();
    pch_pm_init();
    return 0;
}

static u64 spd_total_mb(void) {
    struct smbus sm;
    u64 total = 0;

    if (smbus_init(&sm))
        return 0;
    for (u32 i = 0; i < 2; i++) {
        u8 raw[256];
        struct dimm d;
        if (spd_read(&sm, (u8)(0x50 + i), raw) == 0 &&
            spd_decode(raw, &d) == 0)
            total += d.size_mb;
    }
    return total;
}

/* до raminit: ниже 4G считаем до 0xC0000000, остаток — выше 4G.
 * настоящие TOLUD/TOUUD даст инит памяти. */
u32 board_ram_top(void) {
    u64 all = spd_total_mb() << 20;
    return (u32)(all < 0xC0000000ull ? all : 0xC0000000ull);
}

u64 board_ram_above4g(void) {
    u64 all = spd_total_mb() << 20;
    return all > 0xC0000000ull ? all - 0xC0000000ull : 0;
}
