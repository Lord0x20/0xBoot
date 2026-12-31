/* QEMU q35, the CI reference board: ICH9 ~ QM77, RAM already exists,
 * size comes from CMOS (Bochs/QEMU layout). */
#include "board.h"
#include "pch.h"

const struct board board = {
    .name = "q35",
    .pci_io_lo = 0x0D00,
    .pci_io_hi = 0xFFFF,
    .pci_mem_lo = 0x80000000,
    .pci_mem_hi = 0xFEBFFFFF,
    .log_flash = 0,
    .log_map = 0,
};

int board_init(void) {
    pch_hpet_enable();
    pch_pm_init();
    return 0;
}

int board_e820(struct e820_entry *m, u32 max) {
    return (int)e820_flat(m, max, board_ram_top(), board_ram_above4g());
}

static u8 cmos_read(u8 reg) {
    outb(0x70, reg);
    return inb(0x71);
}

static u32 cmos16(u8 reg) {
    return cmos_read(reg) | ((u32)cmos_read(reg + 1) << 8);
}

/* CMOS fields as in Bochs/QEMU/SeaBIOS:
 * 0x30/31 KB above 1M (up to 64M), 0x34/35 64K blocks 16M..4G,
 * 0x5b..0x5d 64K blocks above 4G. */
u32 board_ram_top(void) {
    u32 ext_kb = cmos16(0x30);
    u32 hi64k = cmos16(0x34);

    if (hi64k)
        return (16u << 20) + (hi64k << 16);
    if (ext_kb)
        return (1u << 20) + (ext_kb << 10);
    return 0;
}

u64 board_ram_above4g(void) {
    u64 blocks = cmos_read(0x5b) | ((u64)cmos_read(0x5c) << 8) |
                 ((u64)cmos_read(0x5d) << 16);
    return blocks << 16;
}
