# X230 — заметки по железу

## флеш

Два чипа SOIC-8 под палмрестом, под чёрной наклейкой (снять клавиатуру + палмрест).

- **нижний 8 МБ** — флеш-дескриптор + ME + GbE. **не трогаем**, только бэкап
- **верхний 4 МБ** — BIOS-регион, reset-вектор на 0xFFFFFFF0

12M образ = `dd` : count=8 → нижний, skip=8 → верхний (так coreboot/libreboot режут).
Проверить по дампу: `ifdtool -d top-4m.bin` — границы регионов (FLREG1 = bios).

Чипы, которые ставят (смотреть маркировку):
Winbond W25Q32/W25Q64, Macronix MX25L3206E/MX25L6406E, Micron N25Q032/064, Eon EN25QH32/64.

Дампы в `hw/` (gitignore): `bottom-8m.bin`, `top-4m.bin`. Читать дважды, сверять sha256.

источники:
- https://github.com/merge/skulls/blob/master/x230/README.md
- https://notgivenby.github.io/heads-wiki/x230-maximized-flashing/
- https://libreboot.org/docs/install/x230_external.html

## платформа

- CPU Ivy Bridge (i5-3320M и т.п.), PCH QM77, DDR3L SO-DIMM ×2
- EC: H8S — не трогаем, он уже стартует плату (кнопка питания, клавиатура, батарея)
- дисплей наша прошивка не инитит, i915 поднимет Linux

## раскладка 0xBoot (верхний 4 МБ чип)

    offset      размер   что
    0x000000    0x3F0000  пусто
    0x3F0000    0x010000  код, VMA 0xFFFF0000..0xFFFFFFFF (топовое 64k окно)
    0x3FFFF0    0x000010  reset-вектор: E9 0D 00 + nop'ы

reset: CS.base=0xFFFF0000, EIP=0xFFF0 → jmp rel16 → 0xFFFF0000.

## адреса (сверять с даташитом PCH / coreboot)

- RCBA: 0xFED1C400, включается в LPC (0:31.0) reg 0xF0 — проверить
- SPIBAR: RCBA + 0x3800 — проверить
- SMBus: 0:31.3
- AHCI: 0:31.2
- reboot: outb(0xCF9, 0x06)

## SPI и breadcrumb-лог

- адресация PCH сквозная: нижний чип 8M = 0x000000..0x7FFFFF, верхний 4M = 0x800000..0xBFFFFF.
  то есть flash addr = 0x800000 + image offset (reset-вектор: 0xBFFFF0).
- SPIBAR = (RCBA & 0xFFFFC000) + 0x3800; RCBA — LPC 0:31.0 cfg 0xF0.
- 0x04 HSFS (u16): FDONE 0x1, FCERR 0x2, FDV 0x4000
- 0x06 HSFC (u16): FGO 0x1, FCYCLE 2:1 (0 rd, 2 wr, 3 erase), FDBC (n-1)<<8
- 0x08 FADDR, 0x10..0x4F FDATA (64 байта), 0xB0 FDOC, 0xB4 FDOD
- BIOS_CNTL (LPC cfg 0xDC): BIOSWE 0x01, BLE 0x02, SMM_BWP 0x20 — ставим BIOSWE, снимаем BLE/SMM_BWP
- размер флеша: FDOC=4 → FLMAP0, FDOC=0x1000 → FLCOMP; size = 1<<(19+(FLCOMP&7)),
  плюс второй чип 1<<(19+((FLCOMP>>3)&7)) если FLMAP0[9:8]!=0
- сверка с coreboot src/southbridge/intel/common/spi.c (GPL-2.0-or-later)

лог: сектор flash 0xBE0000 (image 0x3E0000, маппинг 0xFFFE0000), 8-байтные записи
{0x30327830 = "0x20" LE, step}; пишем в первый слот из FF; нет слота — erase 4k.

## QEMU стенд

    -machine q35 -bios build/0xboot.rom -debugcon stdio
    outb(0xE9, c) → stdout, outb(0xF4, 0x10) → exit code 33

## TODO на железке

- [ ] дампы 8M + 4M, sha256 x2
- [ ] ifdtool -d
- [ ] маркировка чипов на плате
