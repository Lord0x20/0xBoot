#!/bin/sh
# собрать загрузочный диск: MBR + FAT32-раздел 0x0c (старт 2048),
# на нём BZIMAGE (bzImage) и INITRD (initramfs).
set -e
cd "$(dirname "$0")/.."

KERNEL=${1:-/boot/vmlinuz-linux}
INITRD=${2:-build/initrd.img}
OUT=${3:-build/disk.img}

[ -f "$KERNEL" ] || { echo "mkdisk: нет $KERNEL" >&2; exit 1; }
[ -f "$INITRD" ] || { echo "mkdisk: нет $INITRD" >&2; exit 1; }

TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT

# раздел 63M, 4K-кластеры, чтобы цепочка ядра читалась пачками
truncate -s 63M "$TMP/part.img"
mkfs.vfat -F 32 -s 8 -n 0XBOOT "$TMP/part.img" >/dev/null
mcopy -i "$TMP/part.img" "$KERNEL" ::BZIMAGE
mcopy -i "$TMP/part.img" "$INITRD" ::INITRD

truncate -s 64M "$OUT"
dd if="$TMP/part.img" of="$OUT" bs=1M seek=1 conv=notrunc status=none

python3 - "$OUT" <<'EOF'
import struct, sys
out = sys.argv[1]
mbr = bytearray(512)
mbr[0x1BE] = 0x80                      # bootable
mbr[0x1BE + 4] = 0x0C                  # FAT32 LBA
struct.pack_into('<I', mbr, 0x1BE + 8, 2048)          # старт LBA
struct.pack_into('<I', mbr, 0x1BE + 12, 63 * 1024 * 1024 // 512)
mbr[510] = 0x55
mbr[511] = 0xAA
with open(out, 'r+b') as f:
    f.seek(0)
    f.write(mbr)
EOF

echo "mkdisk: $OUT ($(du -h "$OUT" | cut -f1))"
