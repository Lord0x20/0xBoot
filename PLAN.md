# План: 0xBoot под ThinkPad X230

**Цель:** одно-платная x86-64 прошивка: 16-битный reset → long mode → инит DRAM и PCH → Linux с AHCI-диска. Всё плат-специфичное — в `board/x230/`, остальное generic под будущие порты.

**Критерии готовности:**
- [x] QEMU q35: reset → long mode, строка `0xBoot` в debugcon (0xE9), gdb цепляется
- [x] QEMU: Linux 6.x грузится с AHCI до userspace (FAT32 → bzImage → initrd → /init); ACPI enabled
- [x] Код bringup-пути готов: CAR → coreboot-raminit (порт) → стек DRAM → main; flash.sh
      (dump/write-top/read-top/restore), tools/readlog.py, docs/bringup.md
- [ ] На железе: своя прошивка в верхнем 4 МБ чипе, breadcrumb-лог читается программатором,
      restore из бэкапа проверен — **нужен тестер с X230 + CH341A**
- [ ] DRAM: оба SO-DIMM слота, memtest в прошивке проходит (на железе)
- [ ] Linux на железе: power-on → первая строка ядра ≤ 500 мс (сток замерить до старта)
- [ ] Процедура build → flash → restore воспроизводится с нуля по docs (на железе)
- [x] Порт: `src/` не знает про X230, новая плата = новый `board/<name>/` (board/q35 + board/x230, `BOARD=`, `make check`)

**Допущения и факты:**
- X230 = два SOIC-8 под палмрестом: **нижний 8 МБ** (флеш-дескриптор, ME, GbE) и **верхний 4 МБ** (BIOS-регион, reset-вектор). Наша прошивка — **только верхний чип**. Нижний не пишем, только бэкап; me_cleaner/ifd-unlock — опционально после v0.1.
- Платформа: Ivy Bridge, PCH QM77, DDR3L SO-DIMM ×2, EC H8S — EC не трогаем.
- Дисплей не инитим — i915 поднимет Linux. Отладка на железе: breadcrumbs в свободный сектор верхнего чипа.
- Железо: CH341A на 3.3 В + Pomona-клипса; батарея и зарядка вынуты до подключения клипсы.
- Лицензия: заимствуем из coreboot (GPL-2.0) → проект GPL-2.0. Решить до первого заимствования; иначе — только даташиты.

**Шаги:**

1. **Разведка + бэкап + каркас + QEMU** — `docs/notes.md`, `hw/` (вне git), `Makefile`, `src/link.ld`, `src/reset.S`, `src/start.S`, `src/main.c`, `tools/run-qemu.sh` — проверка: дампы 8M+4M сняты; `make run` печатает `0xBoot` в debugcon.
2. **SPI + breadcrumbs** — `src/spi.c`, `src/log.c`, `tools/flash.sh`, `docs/flash.md` — проверка: 4 МБ `0xboot.rom` с reset-вектором в конце; прошил верхний чип → снял → breadcrumb на месте; restore из бэкапа проверен.
3. **DRAM init** — `src/smbus.c`, `src/dram.c`, `src/memtest.c` — проверка: SPD обоих слотов, инит Ivy Bridge, memtest на 1 и 2 планках.
4. **PCH минимум + ACPI + e820** — `src/pch.c`, `src/ahci.c`, `src/e820.c`, `src/acpi/` — проверка: AHCI видит диск; таблицы сходятся по checksum; e820 согласован.
5. **Linux payload** — `src/fat32.c`, `src/linux.c`, `Makefile` — проверка: bzImage+initrd по 64-битному протоколу; power-on → login.
6. **Обвязка** — `src/console.c`, `src/reboot.c`, опционально DSDT/EC — проверка: холодный старт 10/10, reboot, цифры в `docs/bench.md`.
7. **Релиз** — `README.md`, `docs/porting.md`, видео vs сток, тег v0.1, пост.

**Почерк:**
- C99 без libc: `u8/u16/u32/u64`, `static inline` для mmio/in/out, volatile-указатели.
- имена короткие: `spi_read`, `dram_init`, `breadcrumb(STEP_DRAM)`.
- комментарии — только «почему» и «откуда число»; иногда по-русски.
- никаких фреймворков, конфиг-систем и абстракций на будущее; один `die()`.
- коммиты мелкие: `spi: breadcrumb log on top chip`; автор Lord_0x20.

**Риски:**
- кирпич → бэкап обоих чипов, restore проверен до первой записи, нижний чип не трогать
- reset-вектор в верхнем чипе (combined offset 0xBFFFF0) — flash.sh проверяет ID и размер
- ME/дескриптор — отдельным шагом после v0.1
- DRAM init — главный убийца сроков, только по референсу coreboot
- нет UART — breadcrumb-лог делать сразу, не потом

---

**Статус на 2026-12-29.** Кодовая часть плана закрыта в QEMU: шаги 1–6 QEMU-верифицированы
(make check: selftest + 28 host-unittest + сборка BOARD=x230), шаг 5 (raminit) — порт
coreboot с parity-тестами против логов X230. Железная часть не проверялась ни разу
(нет платы): нужен один владелец X230 + CH341A, 20 минут по docs/bringup.md.
до него всё, что вне QEMU, помечено `unverified`.
