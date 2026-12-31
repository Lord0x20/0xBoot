#!/usr/bin/env python3
# tools/mkdsdt.py -> build/dsdt_aml.h: the AML_* offsets must point at real
# _CRS fields, and src/acpi.c must take AML from the generated header.
import os
import re
import subprocess
import sys
import unittest

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
TOOL = os.path.join(ROOT, "tools", "mkdsdt.py")
ACPI = os.path.join(ROOT, "src", "acpi.c")


class Dsdt(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        out = subprocess.run([sys.executable, TOOL], capture_output=True, text=True,
                             check=True).stdout
        cls.defs = {k: int(v) for k, v in re.findall(r"#define (AML_\w+)\s+(\d+)", out)}
        m = re.search(r"dsdt_aml\[\] = \{(.*?)\};", out, re.S)
        cls.aml = bytes(int(x, 16) for x in re.findall(r"0x[0-9A-Fa-f]{2}", m.group(1)))

    def rd16(self, name):
        o = self.defs[name]
        return self.aml[o] | (self.aml[o + 1] << 8)

    def rd32(self, name):
        o = self.defs[name]
        return int.from_bytes(self.aml[o:o + 4], "little")

    def test_offsets_point_to_fields(self):
        # values that mkdsdt.py puts into _CRS (default PCI0 windows)
        self.assertEqual(self.rd16("AML_IO_MIN"), 0x0D00)
        self.assertEqual(self.rd16("AML_IO_MAX"), 0xFFFF)
        self.assertEqual(self.rd16("AML_IO_LEN"), 0xF300)
        self.assertEqual(self.rd32("AML_MEM_MIN"), 0x80000000)
        self.assertEqual(self.rd32("AML_MEM_MAX"), 0xFEBFFFFF)
        self.assertEqual(self.rd32("AML_MEM_LEN"), 0x7EC00000)

    def test_acpi_uses_generated_header(self):
        src = open(ACPI, encoding="utf-8").read()
        self.assertIn('#include "dsdt_aml.h"', src)
        self.assertNotIn("dsdt_aml[] = {", src)      # the blob is not back by hand
        for name in self.defs:
            self.assertNotIn("#define " + name, src)  # offsets not by hand either


if __name__ == "__main__":
    unittest.main()
