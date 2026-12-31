#!/bin/sh
# 0xBoot: X230 flash chips over a CH341A (flashrom).
# 12 MB = bottom chip 8 MB (descriptor/ME/GbE) + top chip 4 MB (BIOS, 0xBoot lives here).
set -e
cd "$(dirname "$0")/.."

FLASHROM=${FLASHROM:-flashrom}
PROG=${PROG:-ch341a_spi}
TOP_CHIP=${TOP_CHIP:-}
BOT_CHIP=${BOT_CHIP:-}
HW=hw

TOP_SIZE=4194304
BOT_SIZE=8388608

die() { echo "flash.sh: $*" >&2; exit 1; }

read_chip() { # $1 file, $2 chip (may be empty)
    if [ -n "$2" ]; then
        "$FLASHROM" -p "$PROG" -c "$2" -r "$1"
    else
        "$FLASHROM" -p "$PROG" -r "$1"
    fi
}

write_chip() { # $1 file, $2 chip
    if [ -n "$2" ]; then
        "$FLASHROM" -p "$PROG" -c "$2" -w "$1" -v
    else
        "$FLASHROM" -p "$PROG" -w "$1" -v
    fi
}

sized() { [ "$(stat -c%s "$1")" -eq "$2" ]; }

dump() {
    mkdir -p "$HW"
    echo "[*] bottom chip 8M -> $HW/bottom-8m.bin (2 reads)"
    read_chip "$HW/bottom-8m.bin" "$BOT_CHIP"
    read_chip "$HW/bottom-8m.2" "$BOT_CHIP"
    cmp "$HW/bottom-8m.bin" "$HW/bottom-8m.2" || die "bottom: reads differ"
    rm -f "$HW/bottom-8m.2"
    sized "$HW/bottom-8m.bin" "$BOT_SIZE" || die "bottom: not 8 MB"

    echo "[*] top chip 4M -> $HW/top-4m.bin (2 reads)"
    read_chip "$HW/top-4m.bin" "$TOP_CHIP"
    read_chip "$HW/top-4m.2" "$TOP_CHIP"
    cmp "$HW/top-4m.bin" "$HW/top-4m.2" || die "top: reads differ"
    rm -f "$HW/top-4m.2"
    sized "$HW/top-4m.bin" "$TOP_SIZE" || die "top: not 4 MB"

    sha256sum "$HW/bottom-8m.bin" "$HW/top-4m.bin"
}

write_top() {
    rom=${1:-build/0xboot.rom}
    [ -f "$rom" ] || die "no $rom"
    sized "$rom" "$TOP_SIZE" || die "$rom: not 4 MB"
    [ -f "$HW/top-4m.bin" ] || die "no $HW/top-4m.bin, run dump first"
    write_chip "$rom" "$TOP_CHIP"
}

read_top() {
    out=${1:-$HW/top-after.bin}
    mkdir -p "$HW"
    read_chip "$out" "$TOP_CHIP"
    sized "$out" "$TOP_SIZE" || die "$out: not 4 MB"
    echo "ok: $out"
}

restore_top() {
    [ -f "$HW/top-4m.bin" ] || die "no $HW/top-4m.bin"
    write_chip "$HW/top-4m.bin" "$TOP_CHIP"
}

restore_bottom() {
    [ -f "$HW/bottom-8m.bin" ] || die "no $HW/bottom-8m.bin"
    write_chip "$HW/bottom-8m.bin" "$BOT_CHIP"
}

split() { # 12M image -> 8M (bottom) + 4M (top)
    img=${1:?usage: flash.sh split <12M image> [dir]}
    dir=${2:-build}
    sized "$img" $((TOP_SIZE + BOT_SIZE)) || die "$img: not 12 MB"
    mkdir -p "$dir"
    dd if="$img" of="$dir/bottom-8m.rom" bs=1M count=8 status=none
    dd if="$img" of="$dir/top-4m.rom" bs=1M skip=8 status=none
    echo "ok: $dir/bottom-8m.rom + $dir/top-4m.rom"
}

join() {
    [ -f "$HW/bottom-8m.bin" ] && [ -f "$HW/top-4m.bin" ] || die "both dumps are needed"
    cat "$HW/bottom-8m.bin" "$HW/top-4m.bin" > "$HW/full-12m.bin"
    echo "ok: $HW/full-12m.bin"
}

usage() {
    cat <<EOF
usage: flash.sh <cmd>
  dump                  read both chips into hw/ (2 reads, cmp, sha256)
  write-top [rom]       write the top chip (default build/0xboot.rom)
  read-top [file]       read the top chip (default hw/top-after.bin)
  restore-top           put stock back into the top chip
  restore-bottom        put stock back into the bottom chip
  split <img12> [dir]   12M image -> bottom-8m.rom + top-4m.rom
  join                  8M + 4M -> hw/full-12m.bin

env: PROG=ch341a_spi TOP_CHIP=MX25L3206E/MX25L3208E BOT_CHIP=... FLASHROM=flashrom
EOF
}

cmd=${1:-}
[ -n "$cmd" ] || { usage; exit 1; }
shift || true
case "$cmd" in
    dump) dump ;;
    write-top) write_top "$@" ;;
    read-top) read_top "$@" ;;
    restore-top) restore_top ;;
    restore-bottom) restore_bottom ;;
    split) split "$@" ;;
    join) join ;;
    *) usage; exit 1 ;;
esac
