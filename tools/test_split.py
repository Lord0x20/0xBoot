#!/usr/bin/env python3
# core/board split checks: src/ knows nothing about a particular board,
# board files are in place. Run: python3 -m unittest discover -s tools
import os
import re
import unittest

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
SRC = os.path.join(ROOT, "src")

# nothing board-specific in src/: x230 bits and q35 bits (CMOS)
FORBIDDEN = [
    (re.compile(r"x230", re.I), "x230 board name"),
    (re.compile(r"be0000", re.I), "x230 breadcrumb sector address"),
    (re.compile(r"fffe0000", re.I), "x230 breadcrumb sector mapping"),
    (re.compile(r"cmos", re.I), "q35 CMOS memory detect"),
]


# x230 .bss lives in the CAR window (0xFEF00000) and dies after x230_leave_car;
# .data sits in the ROM mapping of the flash. So no writable statics in src/:
# q35 would survive them, x230 would break silently.
STATIC_RX = re.compile(r"^\s*static\b(.*)$")
COMMENT_RX = re.compile(r"/\*.*?\*/|//.*")


class Split(unittest.TestCase):
    def test_board_files_exist(self):
        for f in ("board.h",):
            self.assertTrue(os.path.exists(os.path.join(SRC, f)), f"missing src/{f}")
        for f in ("board/q35/board.c", "board/x230/board.c"):
            self.assertTrue(os.path.exists(os.path.join(ROOT, f)), f"missing {f}")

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
        self.assertEqual(hits, [], "board specifics in src/:\n  " + "\n  ".join(hits))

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
                    if "(" in body:                 # functions and prototypes
                        continue
                    if re.search(r"\bconst\b", body):
                        continue
                    hits.append(f"src/{name}:{no}: {line.strip()}")
        self.assertEqual(hits, [], "mutable static in src/ (only works before CAR):\n  " +
                         "\n  ".join(hits))


if __name__ == "__main__":
    unittest.main()
