# 0xBoot

Firmware for the ThinkPad X230: reset -> long mode -> DRAM -> PCH -> Linux from AHCI.
No EDK2, no DXE, no boot manager.

**Need an X230 + CH341A owner for the first hardware run: [#1](https://github.com/Lord0x20/0xBoot/issues/1).**

- plan: [PLAN.md](PLAN.md)
- hardware notes: [docs/notes.md](docs/notes.md)
- flashing: [docs/flash.md](docs/flash.md), real board bringup: [docs/bringup.md](docs/bringup.md)
- porting to another board: [docs/porting.md](docs/porting.md)

## what it prints

QEMU q35, Linux booted from an AHCI disk (`make run`, debugcon on stdout), trimmed:

    $ make run
    0xBoot
    board: q35
    spi: none
    br 00000020
    smbus ok
    dimm0: not ddr3 (00000000)
    dimm1: not ddr3 (00000000)
    acpi ok: 4 tables
    e820: 00000000-0009fbff usable
    e820: 0009fc00-000fffff reserved
    ...
    ahci: model 'QEMU HARDDISK', 64 MB
    linux: bzImage 17044 KB -> 0x01000000
    linux: initrd 0x07fff000 +874, entry 0x01000200
    ... (dmesg via kmsg) ...
    0xBoot: userspace ok

## requirements

Linux host with gcc, ld, python3, qemu-system-x86_64, mtools + dosfstools, and a bzImage
(`KERNEL=/boot/vmlinuz-linux` by default). No hardware needed for the QEMU run.

## build and run

    git clone https://github.com/Lord0x20/0xBoot && cd 0xBoot
    make          # build/0xboot.rom (BOARD=q35), 4 MB
    make run      # QEMU q35, debugcon on stdout; boots Linux to userspace
    make test     # selftest build: spd/smbus/plan/memtest, looks for "selftest PASS"
    make check    # test + host tests (unittest) + BOARD=x230 build (build-x230/)

boards: `board/q35/` (QEMU, reference) and `board/x230/` (real hardware, `BOARD=x230`).
`src/` has no board specifics; `tools/test_split.py` enforces that.

## status

- [x] QEMU: reset -> long mode, debugcon (+CR4.OSFXSR, gcc emits SSE)
- [x] SPI hardware sequencing + breadcrumb log (code), flash.sh (tools/test_flash.py: fake flashrom)
- [~] hardware: SPI, breadcrumbs; waiting for an X230 + CH341A, untested
- [x] SMBus (ICH9 byte-data), DDR3 SPD decoder, frequency/CL plan: `make test`
- [x] memtest (qemu, 4M..5M)
- [x] PCH: RCBA, ECAM 0xE0000000, HPET; SATA in AHCI mode
- [x] ACPI: RSDP/RSDT/XSDT/MADT/MCFG/HPET + checksum verify: `make test`
- [x] e820 from CMOS (Bochs/QEMU layout)
- [x] AHCI: identify + sector read (qemu, build/disk.img on ide.0)
- [x] Linux payload: FAT32, bzImage 64-bit boot, initrd, entry 0x10:0x18: `make run` -> "userspace ok"
- [x] ACPI live: FADT/FACS/DSDT, PM base 0x600 + SCI_EN, PCI0 _CRS (bus/io/mem), ECAM reserved,
      _S5; kernel logs "ACPI: Interpreter enabled", "PM: (supports S0 S5)", root bridge windows
- [x] reboot: 0xCF9 (FADT.reset_reg); selftest triggers it, qemu exits on reset
- [~] no _PRT: kernel complains "PCI INT A: no GSI" (ahci still probes)
- [~] EC (battery/lid/S3): separate piece, needs real hardware anyway
- [x] hardware support, step 1/7: core/board split (board/q35 + board/x230, BOARD=)
- [x] hardware support, step 2/7: X230 SPD vectors from coreboot logs, decoder checked
      against coreboot ddr3.c, selftest on the vectors (4GB/8GB 2R, 4GB 1R)
- [x] hardware support, step 3/7: MC timing register model (raminit_calc):
      cycles + DBP/RAP/OTHP/DTP/RFTP/SRFT == coreboot X230 logs: `make check`
- [x] hardware support, step 4/7: ivb e820 (3G low, 42M hole, above4G;
      TOLUD/TOUUD as in the X230 log), board_e820: host tests + selftest
- [~] hardware support, step 5/7 (code complete): 5a coreboot raminit vendored + parity test;
      5b CAR (MTRR+no-evict) and CAR->DRAM stack; 5c early_pch_init(_native)/early_init_dmi/
      early_thermal_init/systemagent_early_init, full romstage order; only the X230 run is
      left (plus optional USB debug/TXT), unverified

GPL-2.0-or-later, see LICENSE.
