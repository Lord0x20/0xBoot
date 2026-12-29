# 0xBoot

Прошивка под ThinkPad X230: reset → long mode → DRAM → PCH → Linux с AHCI.
Без EDK2, без DXE, без бут-менеджера.

- план: [PLAN.md](PLAN.md)
- заметки по железу: [docs/notes.md](docs/notes.md)
- прошивка флешек: [docs/flash.md](docs/flash.md) · bringup на реальной плате: [docs/bringup.md](docs/bringup.md)
- как портировать на другую плату: [docs/porting.md](docs/porting.md)

## сборка и запуск

    make          # build/0xboot.rom (BOARD=q35), 4 МБ
    make run      # QEMU q35, debugcon в stdout
    make test     # selftest-сборка: spd/smbus/план/memtest, ищет "selftest PASS"
    make check    # test + host-тесты (unittest) + сборка BOARD=x230 (build-x230/)

платы: `board/q35/` (QEMU, эталон) и `board/x230/` (реальное железо, `BOARD=x230`).
в `src/` плат-специфики нет — это проверяет `tools/test_split.py`.

## статус

- [x] QEMU: reset → long mode, debugcon (+CR4.OSFXSR, gcc шлёт SSE)
- [x] SPI hardware sequencing + breadcrumb-лог (код), flash.sh (тест на фейк-flashrom)
- [~] железо: SPI, breadcrumbs — ждёт X230 + CH341A, не проверено
- [x] SMBus (ICH9 byte-data), DDR3 SPD-декодер, план частота/CL — `make test`
- [x] memtest (qemu, 4M..5M)
- [x] PCH: RCBA, ECAM 0xE0000000, HPET; SATA mode AHCI
- [x] ACPI: RSDP/RSDT/XSDT/MADT/MCFG/HPET + проверка checksum — `make test`
- [x] e820 из CMOS (Bochs/QEMU раскладка)
- [x] AHCI: identify + read сектора (qemu, build/disk.img → ide.0)
- [x] Linux payload: FAT32, bzImage 64-bit boot, initrd, вход 0x10:0x18 — `make run` → "userspace ok"
- [x] ACPI живьём: FADT/FACS/DSDT, PMBase 0x600 + SCI_EN, PCI0 _CRS (bus/io/mem), ECAM reserved,
      _S5; ядро: "ACPI: Interpreter enabled", "PM: (supports S0 S5)", root bridge windows
- [x] reboot: 0xCF9 (FADT.reset_reg) — selftest дергает, qemu выходит по ресету
- [~] _PRT нет: ядро ругается "PCI INT A: no GSI" (ahci-драйвер ядра всё равно встаёт)
- [~] EC (батарея/крышка/S3) — отдельный кусок, по-хорошему с железом
- [~] DRAM init: скан SPD и план есть; регистры MC + training — следующее (3b)
- [x] поддержка железа, шаг 1/7: разрез core/board (board/q35 + board/x230, BOARD=)
- [x] поддержка железа, шаг 2/7: SPD-векторы X230 из логов coreboot, сверка декодера
      с coreboot ddr3.c, selftest на векторах (4GB/8GB 2R, 4GB 1R)
- [x] поддержка железа, шаг 3/7: регистровая модель таймингов MC (raminit_calc):
      циклы + DBP/RAP/OTHP/DTP/RFTP/SRFT == логи coreboot X230 — `make check`
- [x] поддержка железа, шаг 4/7: e820 из DRAM для ivb (3G low, 42M дыра, above4G;
      TOLUD/TOUUD как в логе X230), board_e820 — host-тесты + selftest
- [~] поддержка железа, шаг 5/7 (код готов): 5a — coreboot raminit вендорен + parity-тест;
      5b — CAR (MTRR+no-evict) и стек CAR→DRAM; 5c — early_pch_init(_native)/early_init_dmi/
      early_thermal_init/systemagent_early_init, полный romstage-порядок; остался только
      прогон на X230 (и опционально USB-debug/TXT) — unverified
