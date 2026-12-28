# 0xBoot

Прошивка под ThinkPad X230: reset → long mode → DRAM → PCH → Linux с AHCI.
Без EDK2, без DXE, без бут-менеджера.

- план: [PLAN.md](PLAN.md)
- заметки по железу: [docs/notes.md](docs/notes.md)

## сборка и запуск

    make          # build/0xboot.rom, 4 МБ
    make run      # QEMU q35, debugcon в stdout
    make test     # selftest-сборка: spd/smbus/план/memtest, ищет "selftest PASS"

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
- [~] DRAM init: скан SPD и план есть; регистры MC + training — следующее (3b)
- [ ] FADT/DSDT + EC (ядро: "ACPI: Unable to enable ACPI" — таблиц мало)
