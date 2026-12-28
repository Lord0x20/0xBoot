#!/bin/sh
# QEMU стенд: q35, 4M образ в топе 4G. 0xE9 -> stdout, 0xF4 -> выход 33.
# если есть build/disk.img — вешаем его на AHCI-порт 0 (ide.0).
# ALLOW_RESET=1: rc 0 (гость сделал сброс, qemu с -no-reboot вышел) тоже ок.
set -e
cd "$(dirname "$0")/.."

ROM=${1:-build/0xboot.rom}
DISK=${DISK:-build/disk.img}

set --
if [ -f "$DISK" ]; then
    set -- -drive "if=none,id=hd0,format=raw,file=$DISK" \
           -device ide-hd,drive=hd0,bus=ide.0
fi

rc=0
timeout "${QEMU_TIMEOUT:-60}" qemu-system-x86_64 \
    -machine q35 \
    -m 128M \
    -bios "$ROM" \
    -display none \
    -serial file:build/serial.log \
    -debugcon stdio \
    -device isa-debug-exit,iobase=0xf4,iosize=0x04 \
    -no-reboot \
    "$@" || rc=$?

if [ "$rc" -eq 33 ]; then
    exit 0
fi
if [ "$rc" -eq 0 ] && [ "${ALLOW_RESET:-0}" = "1" ]; then
    exit 0
fi
echo "qemu: exit $rc" >&2
exit 1
