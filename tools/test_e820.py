#!/usr/bin/env python3
# e820_ivb: X230 layout (TOLUD hole, stolen 42M, ME UMA 32M).
# Checked against the coreboot board-status log lenovo/x230/4.0-6522 (2x8GB):
#   "Available memory below 4GB: 3072M", "Available memory above 4GB: 13238M",
#   TOLUD 0xc2a00000, TOUUD 0x43b600000, reserved 0xc0000000..0xc29fffff.
import os
import subprocess
import tempfile
import unittest

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))


class E820(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.TemporaryDirectory()
        cls.exef = os.path.join(cls.tmp.name, "harness_e820")
        subprocess.run(["gcc", "-O1", "-Wall", "-Wextra", "-I", os.path.join(ROOT, "src"),
                        "-o", cls.exef, os.path.join(ROOT, "tools", "harness_e820.c"),
                        os.path.join(ROOT, "src", "e820.c"), os.path.join(ROOT, "src", "dbg.c")],
                       check=True, stdout=subprocess.DEVNULL)

    @classmethod
    def tearDownClass(cls):
        cls.tmp.cleanup()

    def run_case(self, mb):
        out = subprocess.run([self.exef, str(mb)], capture_output=True, text=True, check=True)
        entries, top = [], None
        for line in out.stdout.splitlines():
            if line.startswith("top "):
                top = int(line.split()[1])
            else:
                entries.append(tuple(int(x) for x in line.split()))
        return entries, top

    def test_16gb_as_log(self):
        e, top = self.run_case(16384)
        self.assertEqual(len(e), 7)
        self.assertEqual(top, 0xC0000000)      # end of low usable: 3G
        self.assertEqual(e[0], (0, 0x9FC00, 1))
        self.assertEqual(e[1], (0x9FC00, 0x100000 - 0x9FC00, 2))
        self.assertEqual(e[2], (0x100000, 0x2F0000, 1))
        self.assertEqual(e[3], (0x3F0000, 0x1000, 2))
        self.assertEqual(e[4], (0x3F1000, 0xC0000000 - 0x3F1000, 1))
        self.assertEqual(e[5], (0xC0000000, 42 << 20, 2))      # TSEG+GTT+UMA
        self.assertEqual(e[6], (0x100000000, 13238 << 20, 1))
        # as in the coreboot log: TOLUD 0xc2a00000, TOUUD 0x43b600000
        self.assertEqual(e[4][0] + e[4][1] + e[5][1], 0xC2A00000)
        self.assertEqual(e[6][0] + e[6][1], 0x43B600000)

    def test_8gb(self):
        # 4+4 GB: 3 GB usable low, 42M hole, the rest (5046M) above 4G
        e, top = self.run_case(8192)
        self.assertEqual(len(e), 7)
        self.assertEqual(top, 0xC0000000)
        self.assertEqual(e[4], (0x3F1000, 0xC0000000 - 0x3F1000, 1))
        self.assertEqual(e[5], (0xC0000000, 42 << 20, 2))
        self.assertEqual(e[6], (0x100000000, 5046 << 20, 1))

    def test_2gb_small(self):
        # small memory: everything below 4G, 42M stolen on top, no above4g
        e, top = self.run_case(2048)
        self.assertEqual(len(e), 6)
        self.assertEqual(top, 2006 << 20)
        self.assertEqual(e[4], (0x3F1000, (2006 << 20) - 0x3F1000, 1))
        self.assertEqual(e[5], (2006 << 20, 42 << 20, 2))


if __name__ == "__main__":
    unittest.main()
