# 0xBoot

Прошивка под ThinkPad X230: reset → long mode → DRAM → PCH → Linux с AHCI.
Без EDK2, без DXE, без бут-менеджера.

- план: [PLAN.md](PLAN.md)
- заметки по железу: [docs/notes.md](docs/notes.md)

## сборка и запуск

    make          # build/0xboot.rom, 4 МБ
    make run      # QEMU q35, debugcon в stdout

## статус

- [x] QEMU: reset → long mode, печать в debugcon
- [x] SPI hardware sequencing + breadcrumb-лог (код), flash.sh (тест на фейк-flashrom)
- [~] железо: SPI, breadcrumbs — ждёт X230 + CH341A, не проверено
- [ ] DRAM init
- [ ] AHCI + ACPI
- [ ] Linux payload
