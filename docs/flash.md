# Flashing the X230 with a CH341A

Short version: two flash chips under the palmrest, ours is the **top 4 MB** one. The bottom
8 MB chip is never touched, backup only. Restore is verified **before** the first write.

## what you need

- X230 (battery, charger and CMOS coin out just in case), Phillips screwdriver
- CH341A **at 3.3 V** (the cheap ones put 5 V on the lines and you cook the flash or the PCH)
  plus a Pomona SOIC-8 clip
- `flashrom`

## taking it apart

1. 7 screws on the bottom (keyboard/touchpad marks), lift the keyboard, unplug its cable.
2. Pop the palmrest, unplug its cable.
3. Under the black tape near the touchpad there are two SOIC-8 chips:
   - **top 4 MB**: BIOS region, reset vector (`0x800000..0xBFFFFF` in PCH flash address space)
   - **bottom 8 MB**: flash descriptor, ME, GbE (`0x000000..0x7FFFFF`)

## dump (before anything else)

    tools/flash.sh dump

Reads each chip twice, compares, writes `hw/bottom-8m.bin` + `hw/top-4m.bin`, prints sha256.
If flashrom says "multiple flash chip definitions match", name the chip yourself:

    TOP_CHIP="MX25L3206E/MX25L3208E" tools/flash.sh dump

common ones: `MX25L3206E/MX25L3208E`, `W25Q32.V`, `W25Q32.W`, `EN25QH32`, `N25Q032..1E`.

`hw/` is gitignored; keep the backups in two places (local + cloud).

## writing 0xBoot (top chip)

    tools/flash.sh write-top build/0xboot.rom

the script checks the size (4 MB) and that a backup exists, then runs `flashrom -w -v`.

## rollback

    tools/flash.sh restore-top       # stock back into the top chip
    tools/flash.sh restore-bottom    # stock back into the bottom chip (if it was touched)

## misc

    tools/flash.sh split coreboot.rom build/   # 12M image -> bottom-8m.rom + top-4m.rom
    tools/flash.sh join                        # 8M + 4M -> hw/full-12m.bin

`ifdtool -d hw/full-12m.bin` shows the descriptor regions (expect bios = 0x800000..0xBFFFFF).

## if it does not boot

- clip is off by one: check the orientation (pin 1 is the dot on the chip)
- wrong chip flashed: recheck that the image is 4 MB and went into the top chip
- restore stock (`restore-top`), confirm the board is alive, then debug
- PCH refuses to write the BIOS region: check the dump for FLOCKDN and that descriptor
  regions do not fence off the top chip (see `ifdtool -d`)
