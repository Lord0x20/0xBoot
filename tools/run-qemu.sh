#!/bin/sh
# QEMU стенд: q35, 4M образ в топе 4G. 0xE9 -> stdout, 0xF4 -> выход.
set -e
cd "$(dirname "$0")/.."

ROM=${1:-build/0xboot.rom}

rc=0
qemu-system-x86_64 \
    -machine q35 \
    -m 128M \
    -bios "$ROM" \
    -display none \
    -serial none \
    -debugcon stdio \
    -device isa-debug-exit,iobase=0xf4,iosize=0x04 \
    -no-reboot || rc=$?

if [ "$rc" -ne 33 ]; then
    echo "qemu: exit $rc" >&2
    exit 1
fi
