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

    offset      что
    0x000000    пусто (512K)
    0x080000    код/rodata/data, VMA 0xFFC80000 (src/link.ld, ~0x19000)
    0x3E0000    breadcrumb-лог, маппинг 0xFFFE0000 (4K, в образе нули)
    0x3FE000    GDT, VMA 0xFFFFE000
    0x3FF000    early-стабы 16/32, VMA 0xFFFFF000
    0x3FFFF0    reset-вектор, VMA 0xFFFFFFF0: E9 0D F0 + nop'ы

.bss — NOLOAD на 0xFEF00000 (CAR-окно), в образ не входит; после x230_leave_car окно мёртво.
reset: CS.base=0xFFFF0000, EIP=0xFFF0 → jmp rel16 → EIP 0xF000 (0xFFFFF000).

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

## SMBus / SPD / DRAM

- SMBus: PCI 0:31.3, BAR 0x20 (I/O, 32 байта), HOSTC 0x40 (HST_EN 0x01, SMI 0x02, I2C_EN 0x04)
  - обязательно COMMAND.IOSE (0x04 |= 0x01) — без него I/O BAR не декодируется (и в qemu тоже)
  - base: 0x400 (мы выставляем сами, PMBASE в этот момент ещё 0) / 0x55-маска clock gating в cfg 0x80
  - регистры: 0x00 HST_STS (BUSY 0x01, INTR 0x02, ERR 0x1C), 0x02 HST_CNT (BYTE_DATA 0x08, START 0x40),
    0x03 CMD, 0x04 XMIT ((dev<<1)|rw), 0x05 D0, 0x06 D1
  - SPD на 0x50 (dimm0) и 0x51 (dimm1), читаем byte-data (write cmd, read 1 байт)
- SPD DDR3, 256 байт: 2=0x0b, 3=module (3=so-dimm), 4=плотность(3:0)+банки(6:4),
  5=row(5:3)+col(2:0), 7=ранги(5:3)+ширина чипа(2:0), 8=шина; 10/11=MTB; 12=tCK; 14-15=CAS-битмап (CL4=bit0);
  16 tAA, 17 tWR, 18 tRCD, 19 tRRD, 20 tRP, 21-23 tRAS/tRC, 24-25 tRFC, 26 tWTR, 27 tRTP, 28-29 tFAW;
  126-127 CRC16 (poly 0x1021, init 0; 126 байт или 117 если spd[0]&0x80)
- DDR3-1600 tCK=320 (1/256 нс), 1333=384, 1066=480, 800=640
- memtest пока гоняем 4M..5M (в QEMU; на железе — после raminit)
- coreboot native raminit (для Ivy Bridge): raminit_native.c ~753 строки + raminit_common.c ~3008 —
  порт отдельным куском, с нуля слепо не пишем. альтернатива — MRC блоб, решим с платой.

## PCH / ACPI / e820 / AHCI

- PCH: RCBA = LPC 0:31.0 cfg 0xF0 & 0xFFFFC000; ECAM: 0:0.0 cfg 0x60 (PCIEXBAR, 64-бит)
  = 0xE0000000 | 1 (как coreboot на ivy bridge); HPET: RCBA+0x3404 bit7=enable + base 0xFED00000,
  счётчик: HPET+0x10 bit0. SATA mode: 0:31.2 cfg 0x90 = 0x0060 (AHCI, coreboot sata_enable).
- ACPI в RAM 0x3F0000: RSDP(0x3F0000) RSDT(0x3F0100) XSDT(0x3F0200) MADT(0x3F0400)
  MCFG(0x3F0600) HPET(0x3F0700). MADT rev4: CPU LAPIC (0..cpu_count-1), IOAPIC 0xFEC00000,
  irq0->gsi2. MCFG base = ECAM. HPET id = read32(0xFED00000). проверка: csum всех таблиц,
  RSDT и XSDT указывают на одно.
- e820: CMOS как Bochs/QEMU (0x30/31 KB выше 1M, 0x34/35 64K-блоки 16M..4G, 0x5b..5d выше 4G);
  0..0x9FC00 usable, 0x9FC00..1M reserved, 1M..top usable. на X230 это заполнит raminit.
- AHCI: 0:31.2, BAR5→0xF0000000 (если 0), mem+busmaster; GHC.AE; порт с PxSSTS.DET==3;
  scratch: CLB 0x3E0000, FIS 0x3E0400, CT 0x3E0500; PRDT по CT+0x80; заголовок: (1<<16)|5,
  W(bit6)=1 только для записи на диск; FIS: 0x27, 0x80, cmd, lba в 4-6/8-10, dev 0x40, count 12-13;
  IDENTIFY 0xEC (модель — 20 байт с 54, пары байт перевёрнуты; LBA48 — слова 100..103),
  READ DMA EXT 0x25. ждём IS.DHRS, статус = FIS[0x42] (RDY, не ERR/DF/BSY).
- тестовый диск: build/disk.img (8M, в секторе 0 "0xBoot disk test sector"), вешается
  на ide-hd,bus=ide.0 (AHCI-порт 0).

## Linux payload (шаг 5)

- диск: tools/mkdisk.sh -> 64M: MBR (раздел 1 type 0x0C, LBA 2048) + FAT32 (63M, -s 8 = 4K кластер),
  файлы BZIMAGE (= $(KERNEL), /boot/vmlinuz-linux) и INITRD (build/initrd.img).
- initramfs: test/init.c -> build/init (static, -nostdlib, ~9K); cpio newc + gzip,
  внутри только /init. init: syscall 173 (ioperm) на 0xE9/0xF4, outb "userspace ok", outb(0xF4,0x10) -> qemu exit 33.
- fat.c: MBR 0x1BE (+8 lba, +4 type 0x0B/0x0C); BPB: 0x0B bps, 0x0D spc, 0x0E reserved,
  0x10 nfats, 0x24 fat_sz32, 0x2C root_cluster, 0x52 "FAT32"; запись каталога 32Б:
  name[11], attr (0x0F LFN, 0x10 dir), cluster hi 0x14, lo 0x1A, size 0x1C.
  цепочка через FAT (кэш 1 сектор = 128 записей), чтение пачками до 64K.
- linux.c (64-bit boot protocol из Documentation/arch/x86/boot.rst):
  - bzImage: HdrS @0x202, boot_flag @0x1FE, setup_sects @0x1F1, xloadflags @0x236 (bit0 = 64-bit entry),
    pref_address @0x258 (u64), init_size @0x260; kernel part = (setup_sects+1)*512.
    наш vmlinuz: setup_sects 39, init_size 0x4674000, pref_address 0x1000000 -> entry 0x1000200.
  - boot_params @0x10000 (zero page 4K): hdr копия из образа (0x1F1 .. 0x202+[0x201]),
    type_of_loader 0xFF @0x210, code32_start @0x214 = load, ramdisk_image @0x218,
    ramdisk_size @0x21C, cmd_line_ptr @0x228, acpi_rsdp_addr @0x070 = 0x3F0000,
    e820_entries @0x1E8, e820_table @0x2D0 (20Б: addr,size,type).
  - cmdline @0x20000: console=uart8250,io,0x3F8,115200n8 earlycon=uart8250,io,0x3F8,115200n8 nokaslr.
  - initrd в конец RAM: (ram_top - isz) & ~0xFFF (не пересекается с окном [load, load+init_size)).
  - вход: linux_enter.S (rdi=entry, rsi=boot_params, rdx=gdtr): cli, lgdt c GDT
    (0x10 code64, 0x18 data), lretq в 0x10, сегменты 0x18, jmp *rdi.
- e820: 0x3F0000..0x3F0FFF (ACPI-таблицы) отдаём как reserved.
- qemu: -serial file:build/serial.log. ядро видит acpi_rsdp_addr, но пишет
  "ACPI: Unable to enable ACPI": нет FADT/DSDT — это шаг 6.

5c (ранние PCH/DMI/thermal + systemagent — сделано, это закрывает 5):
- вендор: early_pch.c, early_thermal.c (bd82x6x), early_dmi.c, early_init.c (sandybridge),
  bd82x6x/pch.h, bd82x6x/chip.h (в cb/chip.h), common/{gpio,lpc_def,pmbase,rcba}.h,
  common/gpio.c (пропатчен get_gpio_base: простой путь через LPC), variants/x230/gpio.c
  (mainboard_gpio_map), выжимка bd82x6x/common.c (pch_iobp_update, pch_silicon_*, без static-кэшей).
- шимы: arch/{cpu,io}.h, acpi/acpi.h, cf9_reset.h (full_reset), device/smbus_host.h
  (enable_smbus → наш smbus_init), option.h (get_uint_option → дефолт),
  soc/gpio.h (gpio_t, GPIO_LEVEL_*), common/spi.h (типы для chip.h), pci_type.h,
  pci_ops.h + pci_update_config8; types.h: ENV_RAMINIT=1, CONFIG_IGD_DEFAULT_UMA_INDEX=0,
  CONFIG_FIXED_*_MMIO_BASE (RCBA FED1C000, MCHBAR FED10000, DMIBAR FED18000, EPBAR FED19000);
  pch.h: TCO_SPACE_NOT_YET_SPLIT форсирован (нужен TCO1_CNT); device.h: chip_info+pcidev_on_root.
- wrapper raminit.c: pmbase-хелперы, pcidev_on_root (один «включённый» девайс с пустым
  sb-конфигом), enable_smbus, полный порядок coreboot romstage:
  early_pch_init → systemagent_early_init (BARs/PAM/VT-d/графика/PEG) → SAPMCTL →
  ME UMA → wait_txt_clear → wrmsr 0x2e6 → SSKPD reset-check → early_pch_init_native →
  early_init_dmi → early_thermal_init → SPD → dram_find_spds → try_init_dram_ddr3 → хвост.
  (ручная запись GGC убрана: coreboot-овский sandybridge_setup_graphics ставит 32M UMA+2M GTT
  через IGD_DEFAULT_UMA_INDEX=0 — прежняя ручная давала 128M.)
- сборка: board/x230/cb/* + 7 новых файлов; elf ~100K text+rodata+data + .bss в CAR;
  make check зелёный (q35 selftest PASS, unittest, x230 rom 4M), q35 run до userspace.
- не портировано сознательно: early_usb_init (USB-отладка), mainboard_early_init (пустой),
  TXT/DPR, elog, SMM. железо — unverified.

5b (CAR + стек до main, это сделано):
- `board/x230/x230_car.S`:
  - `board_car_setup` (32-bit, до пейджинга, без стека; зовётся из `_start32` под
    `#ifdef BOARD_CAR`, возвращается прыжком на `_start32_cont`): MTRRdefType=0;
    fixed/var MTRR в ноль; MTRR0 = CAR 0xFEF00000+0x80000 WB; MTRR1 = флэш
    0xFFC00000+4M WRPROT (XIP); def type = UC + enable; CR0.CD=0,NW=0 + invd
    (и coreboot-трюк CD=1/invd/CD=0); MSR 0x2e0 (no-evict) = bit0; прогрев по dword
    в каждой 64Б линии CAR; 0x2e0 |= 3; обнулить CAR; esp = 0xFEF80000.
  - `board_pre_main` (64-bit, зовётся из `_start64`): x230_raminit();
    при ошибке — hlt-loop; при успехе — `x230_leave_car(0x200000, _post_car)`.
  - `x230_leave_car`: MTRR2 = WB 0..2M (стек/bss), MTRR0=0, no-evict=0, invd,
    rsp=0x200000, jmp *_post_car (там в start.S зовётся main()).
- `src/start.S`: под `#ifdef BOARD_CAR` (Makefile: -DBOARD_CAR для BOARD=x230) —
  стек в 32-бит ставится (q35: 0x200000, x230: CAR), в `_start64` — jmp
  board_pre_main и метка `_post_car`. имена хуков в src/ без "x230" (test_split).
- link.ld: .bss (ssq_count, sb_cfg) — NOBITS на 0xFEF00000 (CAR-окно; после leave_car
  не используется — writable-статики в src/ запрещены, tools/test_split.py).
  образ не распух: bin 3.5M с 0xFFC80000.
- сделано: make BOARD=x230 (символы board_car_setup/board_pre_main/x230_leave_car/
  _start32_cont/_post_car на месте), make check зелёный (selftest PASS, unittest,
  x230 rom 4M), q35 run до userspace.
- 5c (early_pch_init_native, early_init_dmi, early_thermal_init) — см. раздел 5c выше;
  прогон на X230 по-прежнему unverified.

- лестница breadcrumbs на железе (лог в секторе flash 0xBE0000):
  0x01 — после early_pch_init/systemagent_early_init, до обучения памяти (spi_init в
  x230_raminit); 0x02 — try_init_dram_ddr3 прошёл; 0x10/0x20 — уже main (после CAR→DRAM).
  ME UMA: retry 100000×10мкс (как coreboot ME_RETRY), а не 30 мс.
  запись слота: после spi_write — clflush на строку слота (маппинг флеша кэшируется
  под MTRR WP, SPI-запись идёт мимо кэша — иначе следующий breadcrumb затрёт слот).

## Порт native raminit (шаг 5 поддержки железа)

5a (этот шаг): вендоринг + шимы + сборка + parity-тест.
- `board/x230/cb/` — из coreboot main (GPL-2.0, шапки на месте): raminit_common.c/.h,
  raminit_native.c, raminit_iosav.c, raminit_shared.c, raminit_tables.c/.h,
  sandybridge.h, memmap.h, registers/{mchbar,host_bridge,epbar,dmibar}.h, me.h,
  ddr3.c (вырезан spd_add_smbios17/cbmem; decode+xmp+crc на месте), ddr_common.c;
  в include/: device/dram/{ddr3,common}.h, spd.h, model_206ax.h, chip.h — тоже вендор.
- `board/x230/cb/include/` — шимы: types.h/stdint.h (u8..u64 = uintN_t; CONFIG(x) 0;
  CONFIG_SMM_TSEG_SIZE 8M), console (printk/printram no-op), device/mmio (readNp берут
  uintptr_t), pci_ops (PCI_DEV(dev<<3|fn), bus 0; наш pci.h), delay (udelay),
  static.h (config_of_soc), cpu/{cpu,msr}.h, fixed_bars.h (MCHBAR FED10000, DMIBAR
  FED18000, EPBAR FED19000), i915.h (пустой struct для chip.h).
- `board/x230/raminit.c` — обвязка x230_raminit(): BAR-ы + GGC (UMA 32M+GTT 2M),
  wait_txt_clear, ME UMA (PCI 0:22.0 regs 0x40/0x44), SPD с 0x50/0x51 через наш SMBus,
  dram_find_spds_ddr3/reinit_ctrl (адаптированы из coreboot raminit.c), вызов
  try_init_dram_ddr3(ctrl, fast_boot=0, s3=0, me_uma), fallback-выключение канала,
  хвост: CHANNEL_HASH, set_scrambling_seed, set_normal_operation, final_registers,
  dram_zones(0). die → dbg+hlt, udelay по TSC (MSR 0xCE), system_reset 0xCF9,
  get_platform_type → MOBILE, config_of_soc → {max_mem_clock_mhz 800, spd 0x50/0/0x51/0}.
- линковка: основной код/rodata/data — с 0xFFC80000 (образ с offset 0x80000),
  .bss (ssq_count, sb_cfg) — NOLOAD на 0xFEF00000 (CAR-окно; после leave_car мёртво),
  GDT 0xFFFFE000, early-стабы (.early.16/.early.32) 0xFFFFF000, reset 0xFFFFFFF0,
  reset.S: E9 0D F0 (jmp на EIP 0xF000). Makefile: dd seek=128.
- тест-прокси: `tools/harness_parity.c` + test_ramcalc.VendorParity — вендоренный
  dram_timing() на параметрах лога X230 даёт cwl 8, tRCD 11, … tRFC 208, tREFI 6240 и
  табличные поля 1-в-1 с логом и нашим raminit_calc. `make check`: unittest + selftest
  + x230 rom 4M ok; q35 run по-прежнему до userspace.
- дальше сделано: 5b — CAR и стек до main (x230_car.S), 5c — early_pch_init_native /
  early_init_dmi / early_thermal_init (разделы выше); на железе всё unverified.

## e820 из DRAM (шаг 4 поддержки железа)

- `src/e820.c`: `e820_add`, `e820_low` (0..639K, 640K..1M, 1M..0x3F0000, наши ACPI 0x3F0000..0x3F0FFF),
  `e820_flat` (q35: low + 1M..ram_top), `e820_ivb_layout(total_mb)` + `e820_ivb`.
- ivb (по логу 2×8GB board-status 4.0-6522): usable ниже 4G до 0xC0000000 (3072M),
  stolen 42M (TSEG 8 + GTT 2 + UMA 32) -> TOLUD 0xC2A00000, ME-UMA 32M, остаток выше 4G
  (13238M -> TOUUD 0x43B600000 как в логе). Малая память (<= 3G+74M): всё ниже 4G,
  usable = total-42M, above4g=0. 4+4GB: 3G low / 42M дыра / 5046M above.
  (2M reserved на 0x20000000/0x40000000 из лога — coreboot-специфика, не моделируем;
  настоящие TOLUD/TOUUD подтвердит raminit, шаг 5.)
- `board.h`: + `board_e820(m, max)`; q35 -> e820_flat(CMOS), x230 -> e820_ivb(сумма SPD).
  `board_ram_top()` x230 = usable_low_end (initrd/ядро кладутся под 0xC0000000).
- тесты: `tools/test_e820.py` (host: 16GB==лог, 8GB, 2GB) + те же 3 кейса в selftest.

## Регистровая модель таймингов MC (шаг 3 поддержки железа)

`src/raminit_calc.c/.h` — чистая математика из coreboot (GPL-2.0-only, шапка со ссылками):
`raminit_native.c` (normalize_tclk, get_FRQ/get_*, dram_timing/find_cas_tck),
`raminit_tables.c` (frq_refi/xs/mod/wlo/cke/xpdll/xp/aonpd: [0]=133МГц FRQ3..10, [1]=100МГц FRQ7..12),
`raminit_common.h/.c` (union tc_*_reg, dram_timing_regs). без MCHBAR — только значения.

- normalize_tck: tCK <= стандарта → берём стандарт сверху + base_freq (цепочка 1200/1100/1066/
  1000/933/900/800/700/666/533/400; tCK 320 → 800@133).
- CAS = ceil(tAA/tCK), ищем бит в cas_supported (CL4=bit0); не нашли → tCK++ и заново
  (как find_cas_tck; поэтому "нет CAS" = только пустой cas_supported).
- FRQ = clamp(256000/(tCK*base)): ivy133 3..10, ivy100 7..12, sandy133 3..8.
- циклы: DIV_ROUND_UP(SPD_тайминг, tCK); CWL по таблице get_cwl(tCK); tREFIx9 =
  min(tREFI*89/10, (70000<<8)/tCK)/1024.
- регистры: DBP(tRCD,tRP,tAA=CAS,tCWL,tRAS), RAP(tRRD,tRTP,tCKE,tWTR,tFAW,tWR,tCMD=3),
  OTHP(tXPDLL=min31,tXP=min7,tAONPD,tCPDED=1,tPRPDEN=1), DTP(overclock флаги),
  RFTP(tREFI,tRFC,tREFIx9), SRFTP(tXSDLL=512,tXSOffset,tZQOPER=512-tXSOffset,tMOD-8).

эталоны (логи coreboot X230):
- 8GB 2R (board-status 4.0-6522): [4000]=1c8bbb, [4004]=cc186465, [4298]=6cd01860,
  [42a4]=41f88200 — совпали 1-в-1. [400c]=a08b4 в логе отличается: 2014-й код ставил
  tCPDED/tPRPDEN=0 и odt_delay=2; современный OTHP для этого набора = 0x58b4.
- 4GB 2R (sugarlabs 4.0-6558): tRFC 128 => rftp 0x6c801860 (циклы из "Selected ..." совпали).
- "Selected DRAM frequency: 800 MHz" в логе = DDR3-1600 (800 МГц такт, tCK 320).

тесты: `tools/test_ramcalc.py` (host: gcc harness_ramcalc.c + src/raminit_calc.c;
8GB/4GB golden, ветка base100 FRQ10, откат на медленную частоту, bad freq, пустой cas)
+ те же проверки в селитeсте прошивки на векторах.

## SPD-векторы X230 (шаг 2 поддержки железа)

- `test/spd/*.hex` (256Б), собраны `tools/mkvectors.py`:
  - `x230-4gb-2r` — профиль из реального лога coreboot-4.0-6558 (2014-08-03, cbmem
    log с sugarlabs): 4096MB 2R x8, row 15, col 10, CL5..11, tRFC 160, tCK 1.25,
    tAA/tRCD/tRP 13.125 (FTB!), tRAS 35, tRC 48.125, tWR 15, tRRD 6, tWTR/tRTP 7.5, tFAW 30.
  - `x230-8gb-2r` — board-status lenovo/x230/4.0-6522-ge0ceac3 (2014-07-28):
    8192MB 2R, row 16, CL6..11, tRFC 260, остальное то же.
  - `x230-4gb-1r` — синтетика: 1R, CL4..11, tAA 13.75 без FTB-поправки.
- в логах только декодированные поля; байты собраны так, чтобы coreboot-овский
  `spd_decode_ddr3` выдал ровно их. сверено на хосте: coreboot src/device/dram/ddr3.c
  (обрезан до decode) + ddr_common.c, с шимами в /tmp — вывод 1-в-1 с логами и нашим
  декодером. байт 9 = 0x51 -> ftb=(0x50<<4)/1=1280; spd[35..37]=-125 -> adj=-160
  (1/256 нс): 13.75-0.625=13.125.
- в прошивке: `tools/spd2c.py test/spd/*.hex -> build/spd_vec.h`; selftest гоняет
  3 вектора (все поля + план 1600/cl11), транспорт — запись 4gb-2r в EEPROM 0x50 и чтение
  назад, crc-битфлип. в src/ имена векторов без "x230" (test_split следит).
- `tools/test_spd.py`: независимый CRC-16 + спот-чеки байт по каждому вектору.
- из тех же логов (на будущее, шаг 4-5): 2x8GB i5-3360M -> TOLUD 0xc2a00000,
  TOUUD 0x43b600000; e820 coreboot: RAM 0..0x9ffff, 1M..0x1fffffff, 0x20200000..0x3fffffff,
  0x40200000..0xbfecffff, 0x100000000..0x43b5fffff; 0x20000000/0x40000000 2M reserved.
  coreboot ставит PCIEXBAR=0xf0000000 (64M) — у нас 0xe0000000 (256M) и ABAR 0xf0000000.

## разрез core/board (шаг 1 поддержки железа)

- `src/board.h`: `struct board { name; pci_io_lo/hi; pci_mem_lo/hi; log_flash; log_map }`
  + `board_init()` (PCH: HPET/PM), `board_ram_top()`, `board_ram_above4g()`.
- `board/q35/board.c`: CMOS-детект памяти (бывший e820.c), лога нет (log_flash=0), окна PCI 0xd00..0xffff / 0x80000000..0xfebfffff.
- `board/x230/board.c`: log_flash=0xBE0000, log_map=0xFFFE0000; ram_top/above4g пока
  оценка по SPD (ниже 4G до 0xC0000000), TOLUD уточнить после raminit.
- `src/e820.c`: `e820_build(m, max, ram_top, above4g)` — только раскладка, без источника.
- `src/acpi.c`: DSDT-AML и смещения полей _CRS (AML_IO_*/AML_MEM_*) генерирует
  tools/mkdsdt.py -> build/dsdt_aml.h (как spd2c.py для SPD); окна PCI0._CRS патчатся
  из board. tools/test_dsdt.py держит смещения == полям в AML.
- `src/log.c`: адреса breadcrumb-сектора из board.
- Makefile: `BOARD ?= q35`, `OUT = build | build-$(BOARD)`; `make check` = test +
  `python3 -m unittest discover -s tools` (tools/test_split.py: в src/ нет x230/CMOS/
  адресов лога и нет writable static — .bss живёт в CAR-окне; tools/test_flash.py:
  flash.sh на фейковом flashrom — dump→бэкап, write-top только после dump, restore,
  split/join, несовпадение чтений) + `make BOARD=x230` (4M rom).
  `src/` и `board/` собираются с -Werror, вендор — с подавленными warning'ами.
- попутно: build_dsdt() лил 195 байт DSDT в t[128] — стек переполнялся; t[256].

## ACPI mode + FADT/FACS/DSDT + reboot (шаг 6)

- PM: LPC 0:31.0 cfg 0x40 PMBASE = 0x600|1; cfg 0x44 ACPI_CTRL = 0x80 (ACPI_EN, SCI=IRQ9);
  SCI_EN: outb(0xB2, 0x02) (APM_CNT ACPI_ENABLE) + PM1_CNT |= 1 (inw/outw 0x604), как coreboot pm_init.
  без ACPI_CTRL.ACPI_EN и PMBASE PM-блок в qemu не мапится, а без SCI_EN ядро не считает
  систему в ACPI mode.
- FADT (rev 4, 244): smi_cmd=0! (ACPICA: acpi_hw_get_mode при smi_cmd==0 считает, что
  система УЖЕ в ACPI mode → enable проходит без SMI); PM1a_EVT=0x600, CNT=0x604, TMR=0x608,
  GPE0=0x620; lengths 4/2/4/16; sci_int=9; flags 0x84A5 (WBINVD|PROC_C1|SLP_BUTTON|RTC_S4|
  RESET_REG_SUP|USE_PLATFORM_CLOCK); reset_reg GAS: I/O port 0xCF9, 8 бит, value 0x06;
  x_dsdt/x_firmware_ctrl + X GAS PM-блоков продублированы; iapc_boot_arch 0x0002 (8042).
- FACS: 64 байта, sig "FACS", version 1 @32.
- DSDT AML — tools/mkdsdt.py (руками не править, PkgLength включает сам себя!):
  - Name _S5 Package(4){0,0,0,0} → "ACPI: PM: (supports S0 S5)", poweroff через SLP_TYP=0;
  - Device PCI0 (PNP0A03, EisaId 41 D0 0A 03, _ADR 0):
    _CRS = WordBusNumber 0..0xFF + WordIO 0x0D00..0xFFFF + DWordMemory 0x80000000..0xFEBFFFFF
    (None из них нельзя без EndTag 0x79 0x00 — иначе "failed to parse _CRS method");
  - Device MRES (PNP0C02, _CRS Memory32Fixed 0xE0000000+0x10000000) → ядро:
    "ECAM ... reserved as ACPI motherboard resource" и использует MCFG.
- MCFG: поле сегмента — u16 @52..53, bus start @54, bus end @55 (раньше путали ⇔ ядро
  видело "bus ff-00" и кривой диапазон ECAM).
- reboot: outb(0xCF9, 0x06) (SYS_RST|RC) = FADT.reset_value; selftest в конце дергает
  reboot → qemu с -no-reboot выходит rc 0 (run-qemu: ALLOW_RESET=1; make test грепает PASS).
- init: монтирует devtmpfs и выливает /dev/kmsg в 0xE9 — весь dmesg видно в make run.
- не сделано: _PRT (ядро: "ahci ... can't derive routing for PCI INT A / no GSI"),
  EC/батарея/крышка (нужен EC-драйвер, это уже с железом).

## QEMU стенд

    -machine q35 -bios build/0xboot.rom -debugcon stdio
    outb(0xE9, c) → stdout, outb(0xF4, 0x10) → exit code 33

## TODO на железке

- [ ] дампы 8M + 4M, sha256 x2
- [ ] ifdtool -d
- [ ] маркировка чипов на плате
