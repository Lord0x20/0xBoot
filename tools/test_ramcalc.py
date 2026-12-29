#!/usr/bin/env python3
# Регистровая модель таймингов MC (src/raminit_calc.c) против эталонов:
#  - "Selected ..." и сырые регистры из реальных логов coreboot на X230:
#      board-status lenovo/x230/4.0-6522 (8GB 2R): [4000]=1c8bbb, [4004]=cc186465,
#      [4298]=6cd01860, [42a4]=41f88200, [400c]=a08b4 (старое кодирование OTHP)
#      sugarlabs 4.0-6558 (4GB 2R): tRFC 128T, остальное то же
#  - ветка base_freq=100 (tCK 256 => FRQ 10) по таблицам coreboot raminit_tables.c
import os
import subprocess
import sys
import tempfile
import unittest

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))


def build_harness(tmp):
    exe = os.path.join(tmp, "harness_ramcalc")
    cmd = ["gcc", "-O1", "-Wall", "-Wextra", "-I", os.path.join(ROOT, "src"),
           "-o", exe, os.path.join(ROOT, "tools", "harness_ramcalc.c"),
           os.path.join(ROOT, "src", "raminit_calc.c")]
    subprocess.run(cmd, check=True, stdout=subprocess.DEVNULL)
    return exe


def run_case(exe, ivy, tck, cas, taa, trcd, trp, tras, twr, tfaw, trrd, trtp, twtr, trfc):
    args = [exe] + [str(x) for x in (ivy, tck, cas, taa, trcd, trp, tras, twr, tfaw,
                                     trrd, trtp, twtr, trfc)]
    out = subprocess.run(args, capture_output=True, text=True)
    res = {}
    for line in out.stdout.split():
        if "=" in line:
            k, v = line.split("=", 1)
            res[k] = int(v, 0)
    return out.returncode, res


class RamCalc(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.TemporaryDirectory()
        cls.exef = build_harness(cls.tmp.name)

    @classmethod
    def tearDownClass(cls):
        cls.tmp.cleanup()

    def test_x230_8gb_regs(self):
        # 8GB 2R вектор, DDR3-1600 (tCK 320), taa/trcd/trp 3360, остальное как в SPD
        rc, r = run_case(self.exef, 1, 320, 0xFC, 3360, 3360, 3360, 8960, 3840,
                         7680, 1536, 1920, 1920, 66560)
        self.assertEqual(rc, 0)
        self.assertEqual((r["base"], r["frq"], r["cas"], r["cwl"]), (133, 6, 11, 8))
        self.assertEqual((r["trcd"], r["trp"], r["tras"], r["twr"], r["tfaw"],
                          r["trrd"], r["trtp"], r["twtr"], r["trfc"]),
                         (11, 11, 28, 12, 24, 5, 6, 6, 208))
        self.assertEqual((r["trefi"], r["tmod"], r["txsoffset"], r["twlo"],
                          r["tcke"], r["txpdll"], r["txp"], r["taonpd"]),
                         (6240, 12, 8, 6, 4, 20, 5, 8))
        # регистры совпадают с логом coreboot 4.0-6522 (8GB X230)
        self.assertEqual(r["dbp"], 0x001C8BBB)     # [4000]
        self.assertEqual(r["rap"], 0xCC186465)     # [4004]
        self.assertEqual(r["rftp"], 0x6CD01860)    # [4298]
        self.assertEqual(r["srftp"], 0x41F88200)   # [42a4]
        self.assertEqual(r["dtp"], 0)
        # OTHP: современное кодирование coreboot (tCPDED=1, tPRPDEN=1);
        # в логе 2014 было a08b4 (старое + odt_delay=2)
        self.assertEqual(r["othp"], 0x000058B4)

    def test_x230_4gb_regs(self):
        # 4GB 2R вектор (лог 4.0-6558): tRFC 128 => другой RFTP
        rc, r = run_case(self.exef, 1, 320, 0xFE, 3360, 3360, 3360, 8960, 3840,
                         7680, 1536, 1920, 1920, 40960)
        self.assertEqual(rc, 0)
        self.assertEqual(r["trfc"], 128)
        self.assertEqual(r["dbp"], 0x001C8BBB)
        self.assertEqual(r["rap"], 0xCC186465)
        self.assertEqual(r["rftp"], 0x6C801860)
        self.assertEqual(r["srftp"], 0x41F88200)

    def test_fallback_slower(self):
        # tCK 256, но tAA/tCK=14, а SPD умеет только до CL11 -> coreboot
        # поднимает tCK, пока не найдётся пара (садится на 320/CL11)
        rc, r = run_case(self.exef, 1, 256, 0xFE, 3360, 3360, 3360, 8960, 3840,
                         7680, 1536, 1920, 1920, 40960)
        self.assertEqual(rc, 0)
        self.assertEqual((r["base"], r["frq"], r["cas"]), (133, 6, 11))

    def test_base100_branch(self):
        # tCK 256 (1000МГц такт), base_freq 100, FRQ = 256000/(256*100) = 10
        # tAA 10нс -> CL10 (есть в 0xFE), остаётся на 100МГц опоре
        rc, r = run_case(self.exef, 1, 256, 0xFE, 2560, 3360, 3360, 8960, 3840,
                         7680, 1536, 1920, 1920, 40960)
        self.assertEqual(rc, 0)
        self.assertEqual((r["base"], r["frq"], r["cas"]), (100, 10, 10))
        # таблицы coreboot для 100МГц, FRQ=10 (индекс 3)
        self.assertEqual((r["trefi"], r["tmod"], r["txsoffset"], r["twlo"],
                          r["tcke"], r["txpdll"], r["txp"], r["taonpd"]),
                         (7800, 15, 10, 8, 5, 24, 6, 9))

    def test_bad_freq(self):
        # медленнее минимальных 400МГц (tCK 640) — нормализация не находит частоту
        rc, r = run_case(self.exef, 1, 700, 0xFE, 3360, 3360, 3360, 8960, 3840,
                         7680, 1536, 1920, 1920, 40960)
        self.assertEqual(rc, 1)
        self.assertEqual(r["ret"], -1)

    def test_no_cas(self):
        # ни одной CL в cas_supported -> перебор частот вниз ничего не находит
        rc, r = run_case(self.exef, 1, 320, 0x000, 3360, 3360, 3360, 8960, 3840,
                         7680, 1536, 1920, 1920, 40960)
        self.assertEqual(rc, 1)


class VendorParity(unittest.TestCase):
    """вендоренный coreboot-овский dram_timing() на параметрах лога X230
    (tools/harness_parity.c + board/x230/cb/*.c) даёт те же циклы и табличные
    поля, что наш raminit_calc и лог 4.0-6522."""
    def test_dram_timing_log(self):
        cb = os.path.join(ROOT, "board/x230/cb")
        with tempfile.TemporaryDirectory() as tmp:
            exe = os.path.join(tmp, "parity")
            subprocess.run([
                "gcc", "-O1", "-I" + cb, "-I" + os.path.join(cb, "include"),
                "-I" + os.path.join(ROOT, "src"),
                "-Wno-unused-parameter", "-Wno-sign-compare",
                "-Wno-unused-but-set-variable", "-o", exe,
                os.path.join(ROOT, "tools", "harness_parity.c"),
                os.path.join(cb, "raminit_common.c"),
                os.path.join(cb, "raminit_iosav.c"),
                os.path.join(cb, "raminit_tables.c"),
                os.path.join(cb, "raminit_shared.c"),
            ], check=True, stdout=subprocess.DEVNULL)
            out = subprocess.run([exe], capture_output=True, text=True, check=True)
        res = {}
        for tok in out.stdout.split():
            if "=" in tok:
                k, v = tok.split("=", 1)
                res[k] = int(v, 0)
        self.assertEqual((res["cwl"], res["trcd"], res["trp"], res["tras"], res["twr"],
                          res["tfaw"], res["trrd"], res["trtp"], res["twtr"], res["trfc"]),
                         (8, 11, 11, 28, 12, 24, 5, 6, 6, 208))
        self.assertEqual((res["trefi"], res["tmod"], res["txsoffset"], res["twlo"],
                          res["tcke"], res["txpdll"], res["txp"], res["taonpd"]),
                         (6240, 12, 8, 6, 4, 20, 5, 8))


if __name__ == "__main__":
    unittest.main()
