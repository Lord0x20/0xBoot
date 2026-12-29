#!/usr/bin/env python3
# tools/readlog.py — разбор breadcrumb-лога из дампа флешки X230.
#
# Лог лежит в отдельном 4К-секторе верхнего (4 МБ) чипа: image offset 0x3E0000,
# в общем flash-пространстве PCH 0xBE0000. Записи по 8 байт:
#   {u32 magic = 0x30327830 ("0x20" little-endian), u32 step}
# пишутся по порядку в стёртые (FF) слоты. Оборванная запись (step=FFFFFFFF)
# пропускается, первая полностью FF-пара — конец лога.
#
# usage: readlog.py <dump>   (дамп 4M верхнего чипа или 12M полный)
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
        raise ValueError(f"размер {len(img)}: ждём дамп 4 МБ или 12 МБ")

    recs = []
    for i in range(SECTOR // REC):
        magic, step = struct.unpack_from("<II", img, off + i * REC)
        if magic == 0xFFFFFFFF and step == 0xFFFFFFFF:
            break
        if magic != MAGIC:
            continue
        if step == 0xFFFFFFFF:
            continue        # оборванная запись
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
        print("readlog: лог пуст (сектор не стёрт или не прошит?)")
        return 1
    for i, step in enumerate(recs):
        print(f"rec {i}: step 0x{step:08x}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
