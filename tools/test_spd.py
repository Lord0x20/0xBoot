#!/usr/bin/env python3
# SPD vectors in test/spd/*.hex (256 bytes): format, type, CRC and key fields.
# Profiles come from real coreboot logs on the X230 (see tools/mkvectors.py).
import os
import unittest

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
SPD_DIR = os.path.join(ROOT, "test", "spd")

# name -> raw bytes that must be in the file (spot check against drift)
RAW = {
    "x230-4gb-2r.hex": {12: 10, 14: 0xFE, 16: 110, 35: 0x83, 24: 0x00, 25: 0x05, 5: 0x19},
    "x230-8gb-2r.hex": {12: 10, 14: 0xFC, 16: 110, 35: 0x83, 24: 0x20, 25: 0x08, 5: 0x21},
    "x230-4gb-1r.hex": {12: 10, 14: 0xFF, 16: 110, 35: 0x00, 24: 0x20, 25: 0x08, 5: 0x21},
}


def crc16(data):
    crc = 0
    for b in data:
        crc ^= b << 8
        for _ in range(8):
            crc = ((crc << 1) ^ 0x1021) & 0xFFFF if (crc & 0x8000) else (crc << 1) & 0xFFFF
    return crc


def load(name):
    with open(os.path.join(SPD_DIR, name)) as f:
        return bytes(int(x, 16) for x in f.read().split())


class Vectors(unittest.TestCase):
    def test_vectors_valid(self):
        for name in RAW:
            path = os.path.join(SPD_DIR, name)
            self.assertTrue(os.path.exists(path), f"missing {path}")
            raw = load(name)
            self.assertEqual(len(raw), 256, name)
            self.assertEqual(raw[2], 0x0B, f"{name}: not DDR3")
            self.assertEqual(raw[3], 0x03, f"{name}: not SO-DIMM")
            n = 117 if raw[0] & 0x80 else 126
            self.assertEqual(raw[126] | (raw[127] << 8), crc16(raw[:n]), f"{name}: CRC")

    def test_vectors_fields(self):
        for name, want in RAW.items():
            raw = load(name)
            for off, val in want.items():
                self.assertEqual(raw[off], val, f"{name}: byte {off}")


if __name__ == "__main__":
    unittest.main()
