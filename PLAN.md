# Plan: 0xBoot for the ThinkPad X230

**Goal:** single-board x86-64 firmware: 16-bit reset -> long mode -> DRAM and PCH init -> Linux from an AHCI disk. All board specifics live in `board/x230/`, the rest is generic for future ports.

**Done when:**
- [x] QEMU q35: reset -> long mode, `0xBoot` line on debugcon (0xE9), gdb attaches
- [x] QEMU: Linux 6.x boots from AHCI to userspace (FAT32 -> bzImage -> initrd -> /init); ACPI enabled
- [x] bringup path code complete: CAR -> coreboot raminit (port) -> DRAM stack -> main; flash.sh
      (dump/write-top/read-top/restore), tools/readlog.py, docs/bringup.md
- [ ] On hardware: our firmware in the top 4 MB chip, breadcrumb log readable with the programmer,
      restore from backup verified: **needs a tester with an X230 + CH341A**
- [ ] DRAM: both SO-DIMM slots, in-firmware memtest passes (on hardware)
- [ ] Linux on hardware: power-on -> first kernel line <= 500 ms (measure stock first)
- [ ] build -> flash -> restore reproducible from scratch following docs (on hardware)
- [x] Porting: `src/` knows nothing about the X230, a new board is a new `board/<name>/` (board/q35 + board/x230, `BOARD=`, `make check`)

**Assumptions and facts:**
- X230 has two SOIC-8 chips under the palmrest: **bottom 8 MB** (flash descriptor, ME, GbE) and **top 4 MB** (BIOS region, reset vector). We flash **the top chip only**. Bottom gets backed up and never written; me_cleaner/ifd-unlock optional after v0.1.
- Platform: Ivy Bridge, QM77 PCH, 2x DDR3L SO-DIMM, H8S EC. EC stays untouched.
- We don't init the display; i915 in Linux does. On-hardware debugging: breadcrumbs into a spare sector of the top chip.
- Hardware: CH341A at 3.3 V + Pomona clip; battery and charger out before clipping.
- License: we borrow from coreboot (GPL-2.0) so the project is GPL-2.0. Settle it before the first borrowed file, otherwise datasheets only.

**Steps:**

1. **Recon + backup + skeleton + QEMU**: `docs/notes.md`, `hw/` (not in git), `Makefile`, `src/link.ld`, `src/reset.S`, `src/start.S`, `src/main.c`, `tools/run-qemu.sh`. Check: 8M+4M dumps taken; `make run` prints `0xBoot` on debugcon.
2. **SPI + breadcrumbs**: `src/spi.c`, `src/log.c`, `tools/flash.sh`, `docs/flash.md`. Check: 4 MB `0xboot.rom` with the reset vector at the end; flash top chip -> read back -> breadcrumb is there; restore from backup verified.
3. **DRAM init**: `src/smbus.c`, `src/dram.c`, `src/memtest.c`. Check: SPD from both slots, Ivy Bridge init, memtest on one and two DIMMs.
4. **PCH minimum + ACPI + e820**: `src/pch.c`, `src/ahci.c`, `src/e820.c`, `src/acpi/`. Check: AHCI sees the disk, table checksums pass, e820 consistent.
5. **Linux payload**: `src/fat32.c`, `src/linux.c`, `Makefile`. Check: bzImage+initrd via the 64-bit protocol; power-on -> login.
6. **Trimmings**: `src/console.c`, `src/reboot.c`, DSDT/EC if needed. Check: cold boot 10/10, reboot, numbers in `docs/bench.md`.
7. **Release**: `README.md`, `docs/porting.md`, video vs stock, v0.1 tag, post.

**Style:**
- C99, no libc: `u8/u16/u32/u64`, `static inline` for mmio/in/out, volatile pointers.
- short names: `spi_read`, `dram_init`, `breadcrumb(STEP_DRAM)`.
- comments only say "why" and "where the number comes from".
- no frameworks, no config system, no abstractions for the future; one `die()`.
- small commits, `spi: breadcrumb log on top chip` style; author Lord_0x20.

**Risks:**
- brick -> backups of both chips, restore verified before the first write, bottom chip untouched
- reset vector lives in the top chip (combined offset 0xBFFFF0); flash.sh checks chip ID and size
- ME/descriptor: separate step after v0.1
- DRAM init: main schedule killer, only against the coreboot reference
- no UART: breadcrumb log has to exist from day one

---

**Status as of 2026-12-29.** All code steps are done and verified in QEMU: steps 1-6 pass
`make check` (selftest + 28 host tests + BOARD=x230 build), step 5 (raminit) is a coreboot
port with parity tests against X230 logs. Hardware has never been touched (no board):
one X230 owner + CH341A and 20 minutes per docs/bringup.md is what it takes. Until then
everything outside QEMU is marked `unverified`.
