#!/usr/bin/env python3
# tools/readlog.py: parse the breadcrumb log out of an X230 flash dump.
#
# The log sits in its own 4K sector of the top (4 MB) chip: image offset 0x3E0000,
# PCH flash address 0xBE0000. Records are 8 bytes:
#   {u32 magic = 0x30327830 ("0x20" little-endian), u32 step}
# written into erased (FF) slots in order. A torn record (step=FFFFFFFF) is
# skipped, the first all-FF pair ends the log.
#
# usage: readlog.py <dump>   (4M top chip dump or the full 12M)
import struct
import sys

MAGIC = 0x30327830
SECTOR = 0x1000
REC = 8

OFF_4M = 0x3E0000
OFF_12M = 0xBE0000


def parse(img):
    if len(img) == 4 * 1024 * 1024:
        off = OFF_4M
    elif len(img) == 12 * 1024 * 1024:
        off = OFF_12M
    else:
        raise ValueError(f"size {len(img)}: expected a 4 MB or 12 MB dump")

    recs = []
    for i in range(SECTOR // REC):
        magic, step = struct.unpack_from("<II", img, off + i * REC)
        if magic == 0xFFFFFFFF and step == 0xFFFFFFFF:
            break
        if magic != MAGIC:
            continue
        if step == 0xFFFFFFFF:
            continue        # torn record
        recs.append(step)
    return recs


def main(argv):
    if len(argv) != 2:
        print("usage: readlog.py <dump 4M|12M>", file=sys.stderr)
        return 2
    with open(argv[1], "rb") as f:
        img = f.read()
    try:
        recs = parse(img)
    except ValueError as e:
        print(f"readlog: {e}", file=sys.stderr)
        return 2
    if not recs:
        print("readlog: log is empty (sector not erased or not flashed?)")
        return 1
    for i, step in enumerate(recs):
        print(f"rec {i}: step 0x{step:08x}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
