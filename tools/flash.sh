#!/bin/sh
# 0xBoot: флешки X230 через CH341A (flashrom).
# 12 МБ = нижний чип 8 МБ (descriptor/ME/GbE) + верхний 4 МБ (BIOS, тут живёт 0xBoot).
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

read_chip() { # $1 файл, $2 chip (может быть пустым)
    if [ -n "$2" ]; then
        "$FLASHROM" -p "$PROG" -c "$2" -r "$1"
    else
        "$FLASHROM" -p "$PROG" -r "$1"
    fi
}

write_chip() { # $1 файл, $2 chip
    if [ -n "$2" ]; then
        "$FLASHROM" -p "$PROG" -c "$2" -w "$1" -v
    else
        "$FLASHROM" -p "$PROG" -w "$1" -v
    fi
}

sized() { [ "$(stat -c%s "$1")" -eq "$2" ]; }

dump() {
    mkdir -p "$HW"
    echo "[*] нижний чип 8M -> $HW/bottom-8m.bin (2 чтения)"
    read_chip "$HW/bottom-8m.bin" "$BOT_CHIP"
    read_chip "$HW/bottom-8m.2" "$BOT_CHIP"
    cmp "$HW/bottom-8m.bin" "$HW/bottom-8m.2" || die "нижний: чтения не совпали"
    rm -f "$HW/bottom-8m.2"
    sized "$HW/bottom-8m.bin" "$BOT_SIZE" || die "нижний: не 8 МБ"

    echo "[*] верхний чип 4M -> $HW/top-4m.bin (2 чтения)"
    read_chip "$HW/top-4m.bin" "$TOP_CHIP"
    read_chip "$HW/top-4m.2" "$TOP_CHIP"
    cmp "$HW/top-4m.bin" "$HW/top-4m.2" || die "верхний: чтения не совпали"
    rm -f "$HW/top-4m.2"
    sized "$HW/top-4m.bin" "$TOP_SIZE" || die "верхний: не 4 МБ"

    sha256sum "$HW/bottom-8m.bin" "$HW/top-4m.bin"
}

write_top() {
    rom=${1:-build/0xboot.rom}
    [ -f "$rom" ] || die "нет $rom"
    sized "$rom" "$TOP_SIZE" || die "$rom: не 4 МБ"
    [ -f "$HW/top-4m.bin" ] || die "нет $HW/top-4m.bin — сначала dump"
    write_chip "$rom" "$TOP_CHIP"
}

read_top() {
    out=${1:-$HW/top-after.bin}
    mkdir -p "$HW"
    read_chip "$out" "$TOP_CHIP"
    sized "$out" "$TOP_SIZE" || die "$out: не 4 МБ"
    echo "ok: $out"
}

restore_top() {
    [ -f "$HW/top-4m.bin" ] || die "нет $HW/top-4m.bin"
    write_chip "$HW/top-4m.bin" "$TOP_CHIP"
}

restore_bottom() {
    [ -f "$HW/bottom-8m.bin" ] || die "нет $HW/bottom-8m.bin"
    write_chip "$HW/bottom-8m.bin" "$BOT_CHIP"
}

split() { # 12M образ -> 8M (низ) + 4M (верх)
    img=${1:?usage: flash.sh split <12M image> [dir]}
    dir=${2:-build}
    sized "$img" $((TOP_SIZE + BOT_SIZE)) || die "$img: не 12 МБ"
    mkdir -p "$dir"
    dd if="$img" of="$dir/bottom-8m.rom" bs=1M count=8 status=none
    dd if="$img" of="$dir/top-4m.rom" bs=1M skip=8 status=none
    echo "ok: $dir/bottom-8m.rom + $dir/top-4m.rom"
}

join() {
    [ -f "$HW/bottom-8m.bin" ] && [ -f "$HW/top-4m.bin" ] || die "нужны оба дампа"
    cat "$HW/bottom-8m.bin" "$HW/top-4m.bin" > "$HW/full-12m.bin"
    echo "ok: $HW/full-12m.bin"
}

usage() {
    cat <<EOF
usage: flash.sh <cmd>
  dump                  снять оба чипа в hw/ (2 чтения, cmp, sha256)
  write-top [rom]       прошить верхний чип (default build/0xboot.rom)
  read-top [file]       снять дамп верхнего чипа (default hw/top-after.bin)
  restore-top           вернуть сток в верхний чип
  restore-bottom        вернуть сток в нижний чип
  split <img12> [dir]   12M образ -> bottom-8m.rom + top-4m.rom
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
