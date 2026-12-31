# X230 bringup: 20 minutes for an owner with a CH341A

You need: a ThinkPad X230, a CH341A **at 3.3 V**, a SOIC-8 clip (Pomona), a Linux host with
`flashrom` and `python3`. Build the image on any Linux box:

    make BOARD=x230        # -> build-x230/0xboot.rom, 4 MB (top chip only)

**What gets touched:** the top 4 MB chip only (BIOS region). The bottom 8 MB chip
(descriptor/ME/GbE) is never written, only backed up. Everything is reversible as long
as step 1 was done.

## 1. dump both chips (first thing)

Power off, pull the battery and the charger. Take it apart: 7 screws -> keyboard -> palmrest ->
black tape near the touchpad -> two SOIC-8 chips.

    tools/flash.sh dump

or, if flashrom complains about ambiguous chip definitions:

    TOP_CHIP="MX25L3206E/MX25L3208E" BOT_CHIP="MX25L6406E/MX25L6408E" tools/flash.sh dump

You get `hw/bottom-8m.bin` + `hw/top-4m.bin` (+ sha256). **Copy the backups somewhere else.**

## 2. flash 0xBoot into the top chip

    tools/flash.sh write-top build-x230/0xboot.rom

## 3. power on and wait ~10 seconds

First run is just to see what happens. A black screen is expected (we don't init the display;
if Linux boots, the kernel brings up i915 and you get output).

## 4. grab the log

Power off, clip the **top** chip again, read it back:

    tools/flash.sh read-top hw/top-after.bin
    python3 tools/readlog.py hw/top-after.bin

Expected records on a healthy run:

```
rec 0: step 0x00000001   # early_pch_init + systemagent, before memory training
rec 1: step 0x00000002   # raminit (training) passed
rec 2: step 0x00000010   # main: spi ok (after CAR->DRAM and main)
rec 3: step 0x00000020   # main: started
```

No records at all? Send the sector tail:

    xxd -s 0x3E0000 -l 64 hw/top-after.bin

## 5. what to report

- output of `python3 tools/readlog.py hw/top-after.bin` (or the xxd above)
- sha256 of the original dumps `hw/top-4m.bin` / `hw/bottom-8m.bin`, or the files themselves
- what was on screen / LEDs / how long you waited
- which chip flashrom picked (`TOP_CHIP=...`)
- black screen and an empty log is a result too, send it as is

## if it bricks / won't power on

    tools/flash.sh restore-top      # put stock back into the top chip
    tools/flash.sh restore-bottom   # only if the bottom chip was touched

after restore the board must come back on stock firmware. That is the safety net.
