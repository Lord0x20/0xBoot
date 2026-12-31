#!/usr/bin/env python3
# SPD test vector generator: test/spd/*.hex (256 bytes).
#
# Profiles come from REAL coreboot logs on the X230:
#   x230-4gb-2r: coreboot-4.0-6558 (2014-08-03), cbmem log from sugarlabs:
#                4GB 2R, row 15, CL5..11, tRFC 160ns, tAA/tRCD/tRP 13.125ns (FTB)
#   x230-8gb-2r: board-status lenovo/x230/4.0-6522 (2014-07-28):
#                8GB 2R, row 16, CL6..11, tRFC 260ns, tAA/tRCD/tRP 13.125ns (FTB)
#   x230-4gb-1r: synthetic: 1R, CL4..11, tAA 13.75ns without the FTB correction
#
# The logs only carry decoded fields, no raw bytes, so the bytes are assembled
# so that coreboot's spd_decode_ddr3 yields exactly those values
# (verified on the host, see docs/notes.md).
import os
import sys

def crc16(data):
    crc = 0
    for b in data:
        crc ^= b << 8
        for _ in range(8):
            crc = ((crc << 1) ^ 0x1021) & 0xFFFF if (crc & 0x8000) else (crc << 1) & 0xFFFF
    return crc

def build(density_shift, row, col, ranks, width, cas_mask,
          tras, trc, trfc, ftb_byte, ftb_adj):
    s = bytearray(256)
    s[0] = 0x92          # 117 bytes covered by CRC, 256 total
    s[1] = 0x12          # SPD rev 1.2 (has FTB)
    s[2] = 0x0B          # DDR3
    s[3] = 0x03          # SO-DIMM
    s[4] = density_shift
    s[5] = ((row - 12) << 3) | (col - 9)
    s[6] = 0x02          # 1.35V
    s[7] = ((ranks - 1) << 3) | {4: 0, 8: 1, 16: 2}[width]
    s[8] = 0x03          # bus 64
    s[9] = ftb_byte
    s[10] = 1
    s[11] = 8            # MTB = 1/8 ns
    s[12] = 10           # tCKmin 1.25 ns
    s[14] = cas_mask & 0xFF
    s[15] = cas_mask >> 8
    s[16] = 110          # tAA 13.75 ns (before FTB correction)
    s[17] = 120          # tWR 15 ns
    s[18] = 110          # tRCD
    s[19] = 48           # tRRD 6 ns
    s[20] = 110          # tRP
    s[21] = (((trc >> 8) & 0x0F) << 4) | ((tras >> 8) & 0x0F)
    s[22] = tras & 0xFF
    s[23] = trc & 0xFF
    s[24] = trfc & 0xFF
    s[25] = (trfc >> 8) & 0xFF
    s[26] = 60           # tWTR 7.5 ns
    s[27] = 60           # tRTP 7.5 ns
    s[29] = 240          # tFAW 30 ns
    s[35] = ftb_adj & 0xFF   # tAA; tRCD/tRP below get the same correction
    s[36] = ftb_adj & 0xFF
    s[37] = ftb_adj & 0xFF
    c = crc16(s[:117])
    s[126] = c & 0xFF
    s[127] = c >> 8
    return bytes(s)

VECTORS = {
    # FTB: byte 9 = 0x51 -> ftb = (0x50 << 4) / 1 = 1280 (1/256 ps);
    # adj = (-125 * 1280 - 500) / 1000 = -160 (1/256 ns) => 13.75 - 0.625 = 13.125
    "x230-4gb-2r": build(3, 15, 10, 2, 8, 0xFE, 280, 385, 1280, 0x51, -125),
    "x230-8gb-2r": build(4, 16, 10, 2, 8, 0xFC, 280, 385, 2080, 0x51, -125),
    "x230-4gb-1r": build(4, 16, 10, 1, 8, 0xFF, 280, 385, 2080, 0x11, 0),
}

def main():
    out = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "test", "spd")
    os.makedirs(out, exist_ok=True)
    for name, raw in VECTORS.items():
        with open(os.path.join(out, name + ".hex"), "w") as f:
            for i in range(0, 256, 16):
                f.write(" ".join("%02X" % b for b in raw[i:i + 16]) + "\n")
        print("ok:", name)

if __name__ == "__main__":
    sys.exit(main())
