#!/usr/bin/env python3
# tools/readlog.py: parse the breadcrumb log from an X230 flash dump.
# log: sector 0x3E0000 of the top 4MB chip (flash 0xBE0000), 8-byte records
# {u32 magic=0x30327830 ("0x20"), u32 step}, written into FF slots.
import os
import struct
import subprocess
import sys
import tempfile
import unittest

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
TOOL = os.path.join(ROOT, "tools", "readlog.py")
MAGIC = 0x30327830


def mk_dump(size, log_off, recs):
    img = bytearray(size)
    for i, (magic, step) in enumerate(recs):
        struct.pack_into("<II", img, log_off + i * 8, magic, step)
    # sector tail is FF (erased)
    for off in range(log_off + len(recs) * 8, log_off + 4096):
        img[off] = 0xFF
    return bytes(img)


class Readlog(unittest.TestCase):
    def run_tool(self, img):
        with tempfile.NamedTemporaryFile(suffix=".bin", delete=False) as f:
            f.write(img)
            path = f.name
        try:
            return subprocess.run([sys.executable, TOOL, path],
                                  capture_output=True, text=True)
        finally:
            os.unlink(path)

    def test_4m_dump(self):
        img = mk_dump(4 * 1024 * 1024, 0x3E0000,
                      [(MAGIC, 0x10), (MAGIC, 0x20)])
        r = self.run_tool(img)
        self.assertEqual(r.returncode, 0, r.stderr)
        self.assertIn("rec 0: step 0x00000010", r.stdout)
        self.assertIn("rec 1: step 0x00000020", r.stdout)

    def test_12m_dump(self):
        img = mk_dump(12 * 1024 * 1024, 0xBE0000,
                      [(MAGIC, 0x10), (MAGIC, 0x20), (MAGIC, 0xdeadbeef)])
        r = self.run_tool(img)
        self.assertEqual(r.returncode, 0, r.stderr)
        self.assertIn("rec 2: step 0xdeadbeef", r.stdout)

    def test_partial_slot_skipped(self):
        # a torn record (magic written, step = FF) must not break parsing
        img = mk_dump(4 * 1024 * 1024, 0x3E0000,
                      [(MAGIC, 0x10), (MAGIC, 0xFFFFFFFF), (MAGIC, 0x20)])
        r = self.run_tool(img)
        self.assertEqual(r.returncode, 0, r.stderr)
        self.assertNotIn("0xffffffff", r.stdout)
        self.assertIn("rec 1: step 0x00000020", r.stdout)

    def test_empty_sector(self):
        img = bytes(4 * 1024 * 1024)
        r = self.run_tool(img)
        self.assertEqual(r.returncode, 1)
        self.assertIn("empty", r.stdout)


if __name__ == "__main__":
    unittest.main()
