#!/usr/bin/env python3
# tools/readlog.py — разбор breadcrumb-лога из дампа флешки X230.
# лог: сектор 0x3E0000 верхнего 4МБ чипа (flash 0xBE0000), записи 8 байт
# {u32 magic=0x30327830 ("0x20"), u32 step}, пишутся в слоты из FF.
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
    # хвост сектора — FF (стёрто)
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
        # оборванная запись (магия записана, step = FF) не валит разбор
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
        self.assertIn("пуст", r.stdout)


if __name__ == "__main__":
    unittest.main()
