# Портирование 0xBoot на другую плату

Ядро (`src/`) не знает про конкретную плату — это проверяет `tools/test_split.py`.
Всё плат-специфичное живёт в `board/<name>/`.

## контракт платы (`src/board.h`)

```c
struct board {
    const char *name;
    u32 pci_io_lo, pci_io_hi;      /* окна PCI0._CRS: io */
    u32 pci_mem_lo, pci_mem_hi;    /* окна PCI0._CRS: память под PCI MMIO */
    u32 log_flash, log_map;        /* breadcrumb-сектор: flash-адрес и маппинг; 0 = нет */
};
extern const struct board board;

int board_init(void);                       /* PCH-минимум: HPET, PM (после pre-main) */
int board_e820(struct e820_entry *m, u32 max);
u32 board_ram_top(void);                    /* куда класть initrd/ядро (ниже 4G) */
u64 board_ram_above4g(void);
```

## что ещё плат-специфично

- `BOARD=<name>` в Makefile → образ `build-<name>/0xboot.rom` (4 МБ, верхний чип).
- Если на ресете нет RAM — `-DBOARD_CAR` и хуки в `src/start.S` (`jmp board_car_setup` из
  `_start32`, `jmp board_pre_main` из `_start64`). Образец: `board/x230/x230_car.S`
  (CAR через MTRR+no-evict, `x230_leave_car` — переезд стека на DRAM до `_post_car`).
- Вендоренные файлы coreboot — только в `board/<name>/cb/` (шимы — в `cb/include/`),
  `src/` остаётся чистым. Имена векторов/юнитов в `src/` без имени платы.
- e820 ivb-раскладки (`e820_ivb`) — общие для 7-series; своя — в board.c через `e820_add`.

## порядок работ

1. **board/<name>/board.c**: `struct board`, `board_e820`, `board_init`, ram-хелперы.
   До железа цифры брать из логов coreboot (board-status: TOLUD/TOUUD/e820).
2. **SPD-векторы**: `test/spd/*.hex` (tools/mkvectors.py), ожидания в `src/selftest.c` +
   `tools/test_spd.py`; `make check`.
3. **Тайминги**: `src/raminit_calc.c` уже кросс-платный (sandy/ivy); тесты в `tools/test_ramcalc.py`.
4. **CAR/raminit** (если x86 без RAM на ресете): `board/<name>/cb` + `board/<name>/*_car.S`
   по образцу x230; `make BOARD=<name>`.
5. **Флеш-раскладка**: `log_flash`/`log_map`, `docs/flash.md` под плату (какие чипы, где).
6. **`make check`**: новый board собирается в 4 МБ, q35-тесты и unittest зелёные.
7. **bringup**: `docs/bringup.md` — что снять и прислать;

## что уже generic, трогать не надо

trampoline reset→long mode (`reset.S`/`start.S`), debugcon-печать, ACPI-билдеры
(RSDP..DSDT/FADT, окна PCI из `board`), e820-примитивы, AHCI, FAT32, Linux loader
(64-bit boot protocol), memtest, reboot 0xCF9, ACPI PM init (`pch_pm_init`).
