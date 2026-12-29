#!/usr/bin/env python3
# test/spd/*.hex -> C-массивы для selftest прошивки (build/spd_vec.h)
import os
import sys

def cname(path):
    base = os.path.splitext(os.path.basename(path))[0]
    if base.startswith("x230-"):
        base = base[len("x230-"):]
    return "spd_" + "".join(c if c.isalnum() else "_" for c in base)

def main(paths):
    print("/* сгенерировано tools/spd2c.py из test/spd (hex) — руками не править */")
    for p in sorted(paths):
        raw = bytes(int(x, 16) for x in open(p).read().split())
        if len(raw) != 256:
            raise SystemExit(f"{p}: {len(raw)} байт, а надо 256")
        print(f"static const u8 {cname(p)}[256] = {{")
        for i in range(0, 256, 16):
            print("    " + " ".join("0x%02X," % b for b in raw[i:i + 16]))
        print("};")

if __name__ == "__main__":
    main(sys.argv[1:])
