# Porting 0xBoot to another board

The core (`src/`) knows nothing about any particular board; `tools/test_split.py` checks
that. Everything board-specific lives in `board/<name>/`.

## board contract (`src/board.h`)

```c
struct board {
    const char *name;
    u32 pci_io_lo, pci_io_hi;      /* PCI0._CRS windows: io */
    u32 pci_mem_lo, pci_mem_hi;    /* PCI0._CRS windows: PCI MMIO */
    u32 log_flash, log_map;        /* breadcrumb sector: flash addr and mapping; 0 = none */
};
extern const struct board board;

int board_init(void);                       /* PCH minimum: HPET, PM (after pre-main) */
int board_e820(struct e820_entry *m, u32 max);
u32 board_ram_top(void);                    /* where initrd/kernel go (below 4G) */
u64 board_ram_above4g(void);
```

## what else is board-specific

- `BOARD=<name>` in the Makefile -> `build-<name>/0xboot.rom` (4 MB, top chip).
- No RAM at reset? `-DBOARD_CAR` and the hooks in `src/start.S` (`jmp board_car_setup` from
  `_start32`, `jmp board_pre_main` from `_start64`). Example: `board/x230/x230_car.S`
  (CAR via MTRR+no-evict, `x230_leave_car` moves the stack to DRAM and jumps to `_post_car`).
- Vendored coreboot files go only into `board/<name>/cb/` (shims in `cb/include/`), `src/`
  stays clean. Vector/unit names in `src/` never carry the board name.
- ivb e820 layouts (`e820_ivb`) are shared across 7-series; board-specific entries go
  through `e820_add` in board.c.

## order of work

1. **board/<name>/board.c**: `struct board`, `board_e820`, `board_init`, ram helpers.
   Before hardware exists take the numbers from coreboot logs (board-status: TOLUD/TOUUD/e820).
2. **SPD vectors**: `test/spd/*.hex` (tools/mkvectors.py), expectations in `src/selftest.c` +
   `tools/test_spd.py`; `make check`.
3. **Timings**: `src/raminit_calc.c` is already cross-board (sandy/ivy); tests in `tools/test_ramcalc.py`.
4. **CAR/raminit** (x86 with no RAM at reset): `board/<name>/cb` + `board/<name>/*_car.S`
   following the x230 example; `make BOARD=<name>`.
5. **Flash layout**: `log_flash`/`log_map`, `docs/flash.md` for the board (which chips, where).
6. **`make check`**: the new board builds into 4 MB, q35 tests and unittests stay green.
7. **bringup**: `docs/bringup.md`: what to dump and send back.

## already generic, leave alone

reset->long mode trampoline (`reset.S`/`start.S`), debugcon output, ACPI builders
(RSDP..DSDT/FADT, PCI windows from `board`), e820 primitives, AHCI, FAT32, the Linux loader
(64-bit boot protocol), memtest, reboot 0xCF9, ACPI PM init (`pch_pm_init`).
