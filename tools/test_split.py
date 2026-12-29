#!/usr/bin/env python3
# Проверки разреза core/board: src/ не знает про конкретную плату,
# board-файлы на месте. Запуск: python3 -m unittest discover -s tools
import os
import re
import unittest

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
SRC = os.path.join(ROOT, "src")

# что не должно встречаться в src/: x230-специфика и q35-специфика (CMOS)
FORBIDDEN = [
    (re.compile(r"x230", re.I), "имя платы x230"),
    (re.compile(r"be0000", re.I), "адрес breadcrumb-сектора x230"),
    (re.compile(r"fffe0000", re.I), "маппинг breadcrumb-сектора x230"),
    (re.compile(r"cmos", re.I), "CMOS-детект памяти q35"),
]


# .bss у x230 — в CAR-окне (0xFEF00000) и после x230_leave_car мёртв, .data — в
# ROM-маппинге флеша. Значит, writable static в src/ заводить нельзя: q35 это
# переживёт, x230 — молча сломается.
STATIC_RX = re.compile(r"^\s*static\b(.*)$")
COMMENT_RX = re.compile(r"/\*.*?\*/|//.*")


class Split(unittest.TestCase):
    def test_board_files_exist(self):
        for f in ("board.h",):
            self.assertTrue(os.path.exists(os.path.join(SRC, f)), f"нет src/{f}")
        for f in ("board/q35/board.c", "board/x230/board.c"):
            self.assertTrue(os.path.exists(os.path.join(ROOT, f)), f"нет {f}")

    def test_no_board_specifics_in_src(self):
        hits = []
        for name in sorted(os.listdir(SRC)):
            if not name.endswith((".c", ".h", ".S")):
                continue
            with open(os.path.join(SRC, name), encoding="utf-8", errors="replace") as f:
                text = f.read()
            for rx, what in FORBIDDEN:
                m = rx.search(text)
                if m:
                    hits.append(f"src/{name}: {what} ({m.group(0)!r})")
        self.assertEqual(hits, [], "плат-специфика в src/:\n  " + "\n  ".join(hits))

    def test_no_mutable_statics_in_src(self):
        hits = []
        for name in sorted(os.listdir(SRC)):
            if not name.endswith(".c"):
                continue
            with open(os.path.join(SRC, name), encoding="utf-8", errors="replace") as f:
                for no, line in enumerate(f, 1):
                    m = STATIC_RX.match(line)
                    if not m:
                        continue
                    body = COMMENT_RX.sub("", m.group(1))
                    if "(" in body:                 # функции и прототипы
                        continue
                    if re.search(r"\bconst\b", body):
                        continue
                    hits.append(f"src/{name}:{no}: {line.strip()}")
        self.assertEqual(hits, [], "mutable static в src/ (живёт только до CAR):\n  " +
                         "\n  ".join(hits))


if __name__ == "__main__":
    unittest.main()
