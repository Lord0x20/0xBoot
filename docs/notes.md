# X230 hardware notes

## flash

Two SOIC-8 chips under the palmrest, under black tape (keyboard and palmrest off).

- **bottom 8 MB**: flash descriptor + ME + GbE. **don't touch**, backup only
- **top 4 MB**: BIOS region, reset vector at 0xFFFFFFF0

12M image = `dd`: count=8 -> bottom, skip=8 -> top (the way coreboot/libreboot split it).
Check the dump: `ifdtool -d top-4m.bin` shows the region bounds (FLREG1 = bios).

Chips found on these boards (check the marking):
Winbond W25Q32/W25Q64, Macronix MX25L3206E/MX25L6406E, Micron N25Q032/064, Eon EN25QH32/64.

Dumps go to `hw/` (gitignored): `bottom-8m.bin`, `top-4m.bin`. Read twice, compare sha256.

sources:
- https://github.com/merge/skulls/blob/master/x230/README.md
- https://notgivenby.github.io/heads-wiki/x230-maximized-flashing/
- https://libreboot.org/docs/install/x230_external.html

## platform

- Ivy Bridge CPU (i5-3320M etc), QM77 PCH, 2x DDR3L SO-DIMM
- EC: H8S. leave it alone, it already brings the board up (power button, keyboard, battery)
- our firmware does not init the display; i915 in Linux does

## 0xBoot layout (top 4 MB chip)

    offset      what
    0x000000    empty (512K)
    0x080000    code/rodata/data, VMA 0xFFC80000 (src/link.ld, ~0x19000)
    0x3E0000    breadcrumb log, mapped at 0xFFFE0000 (4K, zero-filled in the image)
    0x3FE000    GDT, VMA 0xFFFFE000
    0x3FF000    early stubs 16/32, VMA 0xFFFFF000
    0x3FFFF0    reset vector, VMA 0xFFFFFFF0: E9 0D F0 + nops

.bss is NOLOAD at 0xFEF00000 (CAR window), not part of the image; dead once x230_leave_car runs.
reset: CS.base=0xFFFF0000, EIP=0xFFF0 -> jmp rel16 -> EIP 0xF000 (0xFFFFF000).

## addresses (check against the PCH datasheet / coreboot)

- RCBA: 0xFED1C400, enabled in LPC (0:31.0) reg 0xF0. verify
- SPIBAR: RCBA + 0x3800. verify
- SMBus: 0:31.3
- AHCI: 0:31.2
- reboot: outb(0xCF9, 0x06)

## SPI and the breadcrumb log

- PCH addresses the flash linearly: bottom 8M = 0x000000..0x7FFFFF, top 4M = 0x800000..0xBFFFFF.
  so flash addr = 0x800000 + image offset (reset vector: 0xBFFFF0).
- SPIBAR = (RCBA & 0xFFFFC000) + 0x3800; RCBA is LPC 0:31.0 cfg 0xF0.
- 0x04 HSFS (u16): FDONE 0x1, FCERR 0x2, FDV 0x4000
- 0x06 HSFC (u16): FGO 0x1, FCYCLE 2:1 (0 rd, 2 wr, 3 erase), FDBC (n-1)<<8
- 0x08 FADDR, 0x10..0x4F FDATA (64 bytes), 0xB0 FDOC, 0xB4 FDOD
- BIOS_CNTL (LPC cfg 0xDC): BIOSWE 0x01, BLE 0x02, SMM_BWP 0x20. set BIOSWE, clear BLE/SMM_BWP
- flash size: FDOC=4 -> FLMAP0, FDOC=0x1000 -> FLCOMP; size = 1<<(19+(FLCOMP&7)),
  plus the second chip 1<<(19+((FLCOMP>>3)&7)) if FLMAP0[9:8]!=0
- cross-checked with coreboot src/southbridge/intel/common/spi.c (GPL-2.0-or-later)

log: flash sector 0xBE0000 (image 0x3E0000, mapped at 0xFFFE0000), 8-byte records
{0x30327830 = "0x20" LE, step}; write to the first FF slot; no slot left -> erase 4k.

## SMBus / SPD / DRAM

- SMBus: PCI 0:31.3, BAR 0x20 (I/O, 32 bytes), HOSTC 0x40 (HST_EN 0x01, SMI 0x02, I2C_EN 0x04)
  - COMMAND.IOSE (0x04 |= 0x01) is required, without it the I/O BAR stays undecoded (in qemu too)
  - base: 0x400 (we set it ourselves, PMBASE is still 0 at that point); clock gating mask 0x55 in cfg 0x80
  - registers: 0x00 HST_STS (BUSY 0x01, INTR 0x02, ERR 0x1C), 0x02 HST_CNT (BYTE_DATA 0x08, START 0x40),
    0x03 CMD, 0x04 XMIT ((dev<<1)|rw), 0x05 D0, 0x06 D1
  - SPD at 0x50 (dimm0) and 0x51 (dimm1), byte-data (write cmd, read 1 byte)
- DDR3 SPD, 256 bytes: 2=0x0b, 3=module (3=so-dimm), 4=density(3:0)+banks(6:4),
  5=row(5:3)+col(2:0), 7=ranks(5:3)+chip width(2:0), 8=bus; 10/11=MTB; 12=tCK; 14-15=CAS bitmap (CL4=bit0);
  16 tAA, 17 tWR, 18 tRCD, 19 tRRD, 20 tRP, 21-23 tRAS/tRC, 24-25 tRFC, 26 tWTR, 27 tRTP, 28-29 tFAW;
  126-127 CRC16 (poly 0x1021, init 0; 126 bytes, or 117 if spd[0]&0x80)
- DDR3-1600 tCK=320 (1/256 ns), 1333=384, 1066=480, 800=640
- memtest still runs 4M..5M (in QEMU; on hardware after raminit)
- coreboot native raminit (Ivy Bridge): raminit_native.c ~753 lines + raminit_common.c ~3008.
  port it as a separate chunk, no blind rewrite from scratch. Alternative is the MRC blob; decided with the board on the table.

## PCH / ACPI / e820 / AHCI

- PCH: RCBA = LPC 0:31.0 cfg 0xF0 & 0xFFFFC000; ECAM: 0:0.0 cfg 0x60 (PCIEXBAR, 64-bit)
  = 0xE0000000 | 1 (like coreboot on ivy bridge); HPET: RCBA+0x3404 bit7=enable + base 0xFED00000,
  counter: HPET+0x10 bit0. SATA mode: 0:31.2 cfg 0x90 = 0x0060 (AHCI, coreboot sata_enable).
- ACPI in RAM 0x3F0000: RSDP(0x3F0000) RSDT(0x3F0100) XSDT(0x3F0200) MADT(0x3F0400)
  MCFG(0x3F0600) HPET(0x3F0700). MADT rev4: CPU LAPIC (0..cpu_count-1), IOAPIC 0xFEC00000,
  irq0->gsi2. MCFG base = ECAM. HPET id = read32(0xFED00000). checks: csum of every table,
  RSDT and XSDT point to the same things.
- e820: CMOS like Bochs/QEMU (0x30/31 KB above 1M, 0x34/35 64K blocks 16M..4G, 0x5b..5d above 4G);
  0..0x9FC00 usable, 0x9FC00..1M reserved, 1M..top usable. on X230 raminit fills this in.
- AHCI: 0:31.2, BAR5->0xF0000000 (if 0), mem+busmaster; GHC.AE; port with PxSSTS.DET==3;
  scratch: CLB 0x3E0000, FIS 0x3E0400, CT 0x3E0500; PRDT at CT+0x80; header: (1<<16)|5,
  W(bit6)=1 only when writing to disk; FIS: 0x27, 0x80, cmd, lba in 4-6/8-10, dev 0x40, count 12-13;
  IDENTIFY 0xEC (model is 20 bytes from 54, byte pairs swapped; LBA48 words 100..103),
  READ DMA EXT 0x25. wait for IS.DHRS, status = FIS[0x42] (RDY, not ERR/DF/BSY).
- test disk: build/disk.img (8M, sector 0 says "0xBoot disk test sector"), attached as
  ide-hd,bus=ide.0 (AHCI port 0).

## Linux payload (step 5)

- disk: tools/mkdisk.sh -> 64M: MBR (part 1 type 0x0C, LBA 2048) + FAT32 (63M, -s 8 = 4K clusters),
  files BZIMAGE (= $(KERNEL), /boot/vmlinuz-linux) and INITRD (build/initrd.img).
- initramfs: test/init.c -> build/init (static, -nostdlib, ~9K); cpio newc + gzip,
  only /init inside. init: syscall 173 (ioperm) on 0xE9/0xF4, outb "userspace ok", outb(0xF4,0x10) -> qemu exit 33.
- fat.c: MBR 0x1BE (+8 lba, +4 type 0x0B/0x0C); BPB: 0x0B bps, 0x0D spc, 0x0E reserved,
  0x10 nfats, 0x24 fat_sz32, 0x2C root_cluster, 0x52 "FAT32"; 32-byte dir entry:
  name[11], attr (0x0F LFN, 0x10 dir), cluster hi 0x14, lo 0x1A, size 0x1C.
  chain via FAT (1 sector cache = 128 entries), reads in chunks up to 64K.
- linux.c (64-bit boot protocol from Documentation/arch/x86/boot.rst):
  - bzImage: HdrS @0x202, boot_flag @0x1FE, setup_sects @0x1F1, xloadflags @0x236 (bit0 = 64-bit entry),
    pref_address @0x258 (u64), init_size @0x260; kernel part = (setup_sects+1)*512.
    our vmlinuz: setup_sects 39, init_size 0x4674000, pref_address 0x1000000 -> entry 0x1000200.
  - boot_params @0x10000 (4K zero page): hdr copied from the image (0x1F1 .. 0x202+[0x201]),
    type_of_loader 0xFF @0x210, code32_start @0x214 = load, ramdisk_image @0x218,
    ramdisk_size @0x21C, cmd_line_ptr @0x228, acpi_rsdp_addr @0x070 = 0x3F0000,
    e820_entries @0x1E8, e820_table @0x2D0 (20B: addr,size,type).
  - cmdline @0x20000: console=uart8250,io,0x3F8,115200n8 earlycon=uart8250,io,0x3F8,115200n8 nokaslr.
  - initrd at the top of RAM: (ram_top - isz) & ~0xFFF (clear of [load, load+init_size)).
  - entry: linux_enter.S (rdi=entry, rsi=boot_params, rdx=gdtr): cli, lgdt with our GDT
    (0x10 code64, 0x18 data), lretq to 0x10, segments 0x18, jmp *rdi.
- e820: 0x3F0000..0x3F0FFF (ACPI tables) handed to the kernel as reserved.
- qemu: -serial file:build/serial.log. kernel sees acpi_rsdp_addr but says
  "ACPI: Unable to enable ACPI": no FADT/DSDT yet, that was step 6.

5c (early PCH/DMI/thermal + systemagent, closes step 5):
- vendored: early_pch.c, early_thermal.c (bd82x6x), early_dmi.c, early_init.c (sandybridge),
  bd82x6x/pch.h, bd82x6x/chip.h (as cb/chip.h), common/{gpio,lpc_def,pmbase,rcba}.h,
  common/gpio.c (patched get_gpio_base: plain LPC path), variants/x230/gpio.c
  (mainboard_gpio_map), trimmed bd82x6x/common.c (pch_iobp_update, pch_silicon_*, no static caches).
- shims: arch/{cpu,io}.h, acpi/acpi.h, cf9_reset.h (full_reset), device/smbus_host.h
  (enable_smbus -> our smbus_init), option.h (get_uint_option -> default),
  soc/gpio.h (gpio_t, GPIO_LEVEL_*), common/spi.h (types for chip.h), pci_type.h,
  pci_ops.h + pci_update_config8; types.h: ENV_RAMINIT=1, CONFIG_IGD_DEFAULT_UMA_INDEX=0,
  CONFIG_FIXED_*_MMIO_BASE (RCBA FED1C000, MCHBAR FED10000, DMIBAR FED18000, EPBAR FED19000);
  pch.h: TCO_SPACE_NOT_YET_SPLIT forced (need TCO1_CNT); device.h: chip_info+pcidev_on_root.
- wrapper raminit.c: pmbase helpers, pcidev_on_root (one "enabled" device with an empty
  sb config), enable_smbus, full coreboot romstage order:
  early_pch_init -> systemagent_early_init (BARs/PAM/VT-d/graphics/PEG) -> SAPMCTL ->
  ME UMA -> wait_txt_clear -> wrmsr 0x2e6 -> SSKPD reset check -> early_pch_init_native ->
  early_init_dmi -> early_thermal_init -> SPD -> dram_find_spds -> try_init_dram_ddr3 -> tail.
  (hand-written GGC store removed: coreboot's sandybridge_setup_graphics sets 32M UMA+2M GTT
  via IGD_DEFAULT_UMA_INDEX=0; the old manual one gave 128M.)
- build: board/x230/cb/* + 7 new files; elf ~100K text+rodata+data + .bss in CAR;
  make check green (q35 selftest PASS, unittest, x230 rom 4M), q35 run to userspace.
- left out on purpose: early_usb_init (USB debug), mainboard_early_init (empty),
  TXT/DPR, elog, SMM. hardware is unverified.

5b (CAR + stack up to main):
- `board/x230/x230_car.S`:
  - `board_car_setup` (32-bit, before paging, no stack; called from `_start32` under
    `#ifdef BOARD_CAR`, returns by jumping to `_start32_cont`): MTRRdefType=0;
    fixed/var MTRRs zeroed; MTRR0 = CAR 0xFEF00000+0x80000 WB; MTRR1 = flash
    0xFFC00000+4M WRPROT (XIP); def type = UC + enable; CR0.CD=0,NW=0 + invd
    (and the coreboot CD=1/invd/CD=0 trick); MSR 0x2e0 (no-evict) = bit0; touch one dword
    per 64B line of CAR; 0x2e0 |= 3; zero CAR; esp = 0xFEF80000.
  - `board_pre_main` (64-bit, called from `_start64`): x230_raminit();
    on error a hlt loop; on success `x230_leave_car(0x200000, _post_car)`.
  - `x230_leave_car`: MTRR2 = WB 0..2M (stack), MTRR0=0, no-evict=0, invd,
    rsp=0x200000, jmp *_post_car (start.S calls main() there).
- `src/start.S`: under `#ifdef BOARD_CAR` (Makefile: -DBOARD_CAR for BOARD=x230) the
  32-bit stack is set (q35: 0x200000, x230: CAR), `_start64` jumps to
  board_pre_main and defines `_post_car`. Hook names in src/ never say "x230" (test_split).
- link.ld: .bss (ssq_count, sb_cfg) is NOLOAD at 0xFEF00000 (CAR window; not used after
  leave_car; writable statics in src/ are banned by tools/test_split.py).
  image did not grow: bin 3.5M starting at 0xFFC80000.
- checks: make BOARD=x230 (board_car_setup/board_pre_main/x230_leave_car/_start32_cont/
  _post_car present), make check green (selftest PASS, unittest, x230 rom 4M), q35 run to userspace.
- 5c (early_pch_init_native, early_init_dmi, early_thermal_init) lives above;
  the X230 run is still unverified.

- breadcrumb ladder on hardware (log in flash sector 0xBE0000):
  0x01 after early_pch_init/systemagent_early_init, before memory training (spi_init in
  x230_raminit); 0x02 try_init_dram_ddr3 passed; 0x10/0x20 already in main (after CAR->DRAM).
  ME UMA: retry 100000x10us (like coreboot ME_RETRY), not 30 ms.
  slot write: clflush the slot line after spi_write (mapped flash is cached under MTRR WP,
  the SPI write bypasses the cache; without the flush the next breadcrumb overwrites the slot).

## native raminit port (hardware support step 5)

5a: vendoring + shims + build + parity test.
- `board/x230/cb/` from coreboot main (GPL-2.0, headers kept): raminit_common.c/.h,
  raminit_native.c, raminit_iosav.c, raminit_shared.c, raminit_tables.c/.h,
  sandybridge.h, memmap.h, registers/{mchbar,host_bridge,epbar,dmibar}.h, me.h,
  ddr3.c (spd_add_smbios17/cbmem cut out; decode+xmp+crc intact), ddr_common.c;
  include/: device/dram/{ddr3,common}.h, spd.h, model_206ax.h, chip.h are vendored too.
- `board/x230/cb/include/` shims: types.h/stdint.h (u8..u64 = uintN_t; CONFIG(x) 0;
  CONFIG_SMM_TSEG_SIZE 8M), console (printk/printram no-op), device/mmio (readNp take
  uintptr_t), pci_ops (PCI_DEV(dev<<3|fn), bus 0; wraps our pci.h), delay (udelay),
  static.h (config_of_soc), cpu/{cpu,msr}.h, fixed_bars.h (MCHBAR FED10000, DMIBAR
  FED18000, EPBAR FED19000), i915.h (empty struct for chip.h).
- `board/x230/raminit.c` glue: x230_raminit(), wait_txt_clear, ME UMA (PCI 0:22.0 regs
  0x40/0x44), SPD from 0x50/0x51 via our SMBus, dram_find_spds_ddr3/reinit_ctrl
  (adapted from coreboot raminit.c), try_init_dram_ddr3(ctrl, fast_boot=0, s3=0, me_uma),
  channel-disable fallback, tail: CHANNEL_HASH, set_scrambling_seed, set_normal_operation,
  final_registers, dram_zones(0). die -> dbg+hlt, udelay via TSC (MSR 0xCE),
  system_reset 0xCF9, get_platform_type -> MOBILE, config_of_soc -> {max_mem_clock_mhz 800,
  spd 0x50/0/0x51/0}.
- linking: main code/rodata/data from 0xFFC80000 (image offset 0x80000),
  .bss (ssq_count, sb_cfg) NOLOAD at 0xFEF00000 (CAR window; dead after leave_car),
  GDT 0xFFFFE000, early stubs (.early.16/.early.32) 0xFFFFF000, reset 0xFFFFFFF0,
  reset.S: E9 0D F0 (jmp to EIP 0xF000). Makefile: dd seek=128.
- proxy test: `tools/harness_parity.c` + test_ramcalc.VendorParity runs the vendored
  dram_timing() on X230 log parameters: cwl 8, tRCD 11, ... tRFC 208, tREFI 6240 and the
  table fields match the log and our raminit_calc 1:1. `make check`: unittest + selftest
  + x230 rom 4M ok; q35 run still goes to userspace.
- later done: 5b CAR and the stack up to main (x230_car.S), 5c early_pch_init_native /
  early_init_dmi / early_thermal_init (sections above); all unverified on hardware.

## e820 from DRAM (hardware support step 4)

- `src/e820.c`: `e820_add`, `e820_low` (0..639K, 640K..1M, 1M..0x3F0000, our ACPI 0x3F0000..0x3F0FFF),
  `e820_flat` (q35: low + 1M..ram_top), `e820_ivb_layout(total_mb)` + `e820_ivb`.
- ivb (from the 2x8GB board-status 4.0-6522 log): usable below 4G up to 0xC0000000 (3072M),
  stolen 42M (TSEG 8 + GTT 2 + UMA 32) -> TOLUD 0xC2A00000, ME UMA 32M, the rest above 4G
  (13238M -> TOUUD 0x43B600000, same as the log). Small memory (<= 3G+74M): everything below
  4G, usable = total-42M, above4g=0. 4+4GB: 3G low / 42M hole / 5046M above.
  (2M reserved at 0x20000000/0x40000000 in the log is coreboot specifics, not modelled;
  the real TOLUD/TOUUD will be confirmed by raminit, step 5.)
- `board.h`: + `board_e820(m, max)`; q35 -> e820_flat(CMOS), x230 -> e820_ivb(SPD sum).
  x230 `board_ram_top()` = usable_low_end (initrd/kernel go below 0xC0000000).
- tests: `tools/test_e820.py` (host: 16GB == log, 8GB, 2GB) + the same 3 cases in selftest.

## MC timing register model (hardware support step 3)

`src/raminit_calc.c/.h` is the pure math from coreboot (GPL-2.0-only, header has the refs):
`raminit_native.c` (normalize_tclk, get_FRQ/get_*, dram_timing/find_cas_tck),
`raminit_tables.c` (frq_refi/xs/mod/wlo/cke/xpdll/xp/aonpd: [0]=133MHz FRQ3..10, [1]=100MHz FRQ7..12),
`raminit_common.h/.c` (union tc_*_reg, dram_timing_regs). no MCHBAR, values only.

- normalize_tck: tCK <= standard -> take that standard and base_freq (table 1200/1100/1066/
  1000/933/900/800/700/666/533/400; tCK 320 -> 800@133).
- CAS = ceil(tAA/tCK), find the bit in cas_supported (CL4=bit0); none -> tCK++ and retry
  (like find_cas_tck; so "no CAS" happens only with an empty cas_supported).
- FRQ = clamp(256000/(tCK*base)): ivy133 3..10, ivy100 7..12, sandy133 3..8.
- cycles: DIV_ROUND_UP(SPD timing, tCK); CWL from get_cwl(tCK); tREFIx9 =
  min(tREFI*89/10, (70000<<8)/tCK)/1024.
- registers: DBP(tRCD,tRP,tAA=CAS,tCWL,tRAS), RAP(tRRD,tRTP,tCKE,tWTR,tFAW,tWR,tCMD=3),
  OTHP(tXPDLL=min31,tXP=min7,tAONPD,tCPDED=1,tPRPDEN=1), DTP(oc flags),
  RFTP(tREFI,tRFC,tREFIx9), SRFTP(tXSDLL=512,tXSOffset,tZQOPER=512-tXSOffset,tMOD-8).

golden refs (coreboot X230 logs):
- 8GB 2R (board-status 4.0-6522): [4000]=1c8bbb, [4004]=cc186465, [4298]=6cd01860,
  [42a4]=41f88200, all match 1:1. [400c]=a08b4 in the log differs: the 2014 code set
  tCPDED/tPRPDEN=0 and odt_delay=2; the modern OTHP for this set is 0x58b4.
- 4GB 2R (sugarlabs 4.0-6558): tRFC 128 => rftp 0x6c801860 ("Selected ..." cycles matched).
- "Selected DRAM frequency: 800 MHz" in the log means DDR3-1600 (800 MHz clock, tCK 320).

tests: `tools/test_ramcalc.py` (host: gcc harness_ramcalc.c + src/raminit_calc.c;
8GB/4GB golden, base100 FRQ10 branch, fallback to a slower clock, bad freq, empty cas)
+ the same checks in the firmware selftest on the vectors.

## X230 SPD vectors (hardware support step 2)

- `test/spd/*.hex` (256B), built by `tools/mkvectors.py`:
  - `x230-4gb-2r`: profile from the real coreboot-4.0-6558 log (2014-08-03, cbmem log
    from sugarlabs): 4096MB 2R x8, row 15, col 10, CL5..11, tRFC 160, tCK 1.25,
    tAA/tRCD/tRP 13.125 (FTB!), tRAS 35, tRC 48.125, tWR 15, tRRD 6, tWTR/tRTP 7.5, tFAW 30.
  - `x230-8gb-2r`: board-status lenovo/x230/4.0-6522-ge0ceac3 (2014-07-28):
    8192MB 2R, row 16, CL6..11, tRFC 260, rest the same.
  - `x230-4gb-1r`: synthetic: 1R, CL4..11, tAA 13.75 without the FTB correction.
- the logs only have decoded fields; the bytes are assembled so that coreboot's
  `spd_decode_ddr3` yields exactly those values. verified on the host: coreboot
  src/device/dram/ddr3.c (trimmed to decode) + ddr_common.c with shims in /tmp; output
  matches the logs and our decoder 1:1. byte 9 = 0x51 -> ftb=(0x50<<4)/1=1280;
  spd[35..37]=-125 -> adj=-160 (1/256 ns): 13.75-0.625=13.125.
- in firmware: `tools/spd2c.py test/spd/*.hex -> build/spd_vec.h`; selftest runs all
  3 vectors (every field + 1600/cl11 plan), transport test writes 4gb-2r into the EEPROM
  at 0x50 and reads it back, crc bitflip. vector names in src/ have no "x230" (test_split watches).
- `tools/test_spd.py`: independent CRC-16 + byte spot checks per vector.
- more from the same logs (for later, steps 4-5): 2x8GB i5-3360M -> TOLUD 0xc2a00000,
  TOUUD 0x43b600000; coreboot e820: RAM 0..0x9ffff, 1M..0x1fffffff, 0x20200000..0x3fffffff,
  0x40200000..0xbfecffff, 0x100000000..0x43b5fffff; 2M reserved at 0x20000000/0x40000000.
  coreboot sets PCIEXBAR=0xf0000000 (64M), we use 0xe0000000 (256M) and ABAR 0xf0000000.

## core/board split (hardware support step 1)

- `src/board.h`: `struct board { name; pci_io_lo/hi; pci_mem_lo/hi; log_flash; log_map }`
  + `board_init()` (PCH: HPET/PM), `board_ram_top()`, `board_ram_above4g()`.
- `board/q35/board.c`: CMOS memory detect (moved out of e820.c), no log (log_flash=0),
  PCI windows 0xd00..0xffff / 0x80000000..0xfebfffff.
- `board/x230/board.c`: log_flash=0xBE0000, log_map=0xFFFE0000; ram_top/above4g are still
  an SPD estimate (below 4G up to 0xC0000000), TOLUD to be replaced after raminit.
- `src/e820.c`: `e820_build(m, max, ram_top, above4g)`, layout only, no source.
- `src/acpi.c`: DSDT AML and the _CRS field offsets (AML_IO_*/AML_MEM_*) come from
  tools/mkdsdt.py -> build/dsdt_aml.h (same idea as spd2c.py for SPD); PCI0._CRS windows are
  patched from board. tools/test_dsdt.py keeps offsets == fields in the AML.
- `src/log.c`: breadcrumb sector addresses come from board.
- Makefile: `BOARD ?= q35`, `OUT = build | build-$(BOARD)`; `make check` = test +
  `python3 -m unittest discover -s tools` (tools/test_split.py: no x230/CMOS/log addresses
  in src/ and no writable statics, .bss lives in the CAR window; tools/test_flash.py:
  flash.sh against a fake flashrom: dump->backup, write-top only after dump, restore,
  split/join, read mismatch) + `make BOARD=x230` (4M rom).
  `src/` and `board/` build with -Werror, vendor gets warnings suppressed.
- side fix: build_dsdt() poured 195 bytes of DSDT into t[128] and smashed the stack; t[256] now.

## ACPI mode + FADT/FACS/DSDT + reboot (step 6)

- PM: LPC 0:31.0 cfg 0x40 PMBASE = 0x600|1; cfg 0x44 ACPI_CTRL = 0x80 (ACPI_EN, SCI=IRQ9);
  SCI_EN: outb(0xB2, 0x02) (APM_CNT ACPI_ENABLE) + PM1_CNT |= 1 (inw/outw 0x604), like coreboot pm_init.
  without ACPI_CTRL.ACPI_EN and PMBASE the PM block stays unmapped in qemu, and without
  SCI_EN the kernel does not consider the system in ACPI mode.
- FADT (rev 4, 244): smi_cmd=0! (ACPICA acpi_hw_get_mode treats smi_cmd==0 as "already in
  ACPI mode" -> enable path goes without SMI); PM1a_EVT=0x600, CNT=0x604, TMR=0x608,
  GPE0=0x620; lengths 4/2/4/16; sci_int=9; flags 0x84A5 (WBINVD|PROC_C1|SLP_BUTTON|RTC_S4|
  RESET_REG_SUP|USE_PLATFORM_CLOCK); reset_reg GAS: I/O port 0xCF9, 8 bit, value 0x06;
  x_dsdt/x_firmware_ctrl + X GAS PM blocks duplicated; iapc_boot_arch 0x0002 (8042).
- FACS: 64 bytes, sig "FACS", version 1 @32.
- DSDT AML from tools/mkdsdt.py (don't hand-edit; PkgLength includes itself!):
  - Name _S5 Package(4){0,0,0,0} -> "ACPI: PM: (supports S0 S5)", poweroff via SLP_TYP=0;
  - Device PCI0 (PNP0A03, EisaId 41 D0 0A 03, _ADR 0):
    _CRS = WordBusNumber 0..0xFF + WordIO 0x0D00..0xFFFF + DWordMemory 0x80000000..0xFEBFFFFF
    (EndTag 0x79 0x00 is mandatory, without it "failed to parse _CRS method");
  - Device MRES (PNP0C02, _CRS Memory32Fixed 0xE0000000+0x10000000) -> kernel logs
    "ECAM ... reserved as ACPI motherboard resource" and uses MCFG.
- MCFG: segment field is u16 @52..53, bus start @54, bus end @55 (we once swapped them and
  the kernel saw "bus ff-00" and a bogus ECAM range).
- reboot: outb(0xCF9, 0x06) (SYS_RST|RC) = FADT.reset_value; selftest triggers reboot at
  the end -> qemu with -no-reboot exits rc 0 (run-qemu: ALLOW_RESET=1; make test greps PASS).
- init: mounts devtmpfs and dumps /dev/kmsg to 0xE9, so all of dmesg shows up in make run.
- not done: _PRT (kernel says "ahci ... can't derive routing for PCI INT A / no GSI"),
  EC/battery/lid (needs an EC driver, that's hardware work).

## QEMU bench

    -machine q35 -bios build/0xboot.rom -debugcon stdio
    outb(0xE9, c) -> stdout, outb(0xF4, 0x10) -> exit code 33

## TODO on hardware

- [ ] 8M + 4M dumps, sha256 x2
- [ ] ifdtool -d
- [ ] note the chip markings on the board
