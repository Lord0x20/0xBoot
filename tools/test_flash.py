#!/usr/bin/env python3
# tools/flash.sh against a fake flashrom: dump -> backup, write-top only after
# dump, restore, read-top, split/join, read mismatch. no CH341A needed.
import os
import shutil
import subprocess
import tempfile
import unittest

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
FLASH_SH = os.path.join(ROOT, "tools", "flash.sh")

# -p <prog> -c <chip> -r <file> | -w <file> -v ; "chip" = store/<chip>.img
FAKE = r'''#!/usr/bin/env python3
import os
import sys

store = os.environ["FAKE_STORE"]
chip = ""
rd = wr = None
verify = False
a = sys.argv[1:]
i = 0
while i < len(a):
    if a[i] == "-c":
        chip = a[i + 1]
        i += 2
    elif a[i] == "-r":
        rd = a[i + 1]
        i += 2
    elif a[i] == "-w":
        wr = a[i + 1]
        i += 2
    elif a[i] == "-v":
        verify = True
        i += 1
    elif a[i] == "-p":
        i += 2
    else:
        sys.exit("fake flashrom: bad arg " + a[i])
if not chip:
    sys.exit("fake flashrom: -c <chip> required")
img = os.path.join(store, chip + ".img")
if rd:
    data = bytearray(open(img, "rb").read())
    if os.environ.get("FAKE_FLAKY"):
        tick = os.path.join(store, "tick")
        n = int(open(tick).read()) if os.path.exists(tick) else 0
        open(tick, "w").write(str(n + 1))
        if n & 1:
            data[0] ^= 0xFF
    open(rd, "wb").write(data)
elif wr:
    if not verify:
        sys.exit("fake flashrom: -w without -v")
    open(img, "wb").write(open(wr, "rb").read())
else:
    sys.exit("fake flashrom: neither -r nor -w")
'''


class Flash(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        d = self.dir = self.tmp.name
        os.makedirs(os.path.join(d, "tools"))
        os.makedirs(os.path.join(d, "build"))
        shutil.copy2(FLASH_SH, os.path.join(d, "tools", "flash.sh"))
        fake = os.path.join(d, "fake_flashrom.py")
        with open(fake, "w") as f:
            f.write(FAKE)
        os.chmod(fake, 0o755)
        self.store = os.path.join(d, "store")
        os.makedirs(self.store)
        self.top = bytes((i * 7 + 1) & 0xFF for i in range(4 * 1024 * 1024))
        self.bot = bytes((i * 13 + 5) & 0xFF for i in range(8 * 1024 * 1024))
        open(os.path.join(self.store, "top.img"), "wb").write(self.top)
        open(os.path.join(self.store, "bottom.img"), "wb").write(self.bot)
        self.env = dict(os.environ, FLASHROM=fake, PROG="fake",
                        TOP_CHIP="top", BOT_CHIP="bottom", FAKE_STORE=self.store)

    def tearDown(self):
        self.tmp.cleanup()

    def run_sh(self, *args, env=None):
        return subprocess.run(["sh", os.path.join(self.dir, "tools", "flash.sh"), *args],
                              cwd=self.dir, env=env or self.env,
                              capture_output=True, text=True)

    def store_file(self, name):
        return open(os.path.join(self.store, name + ".img"), "rb").read()

    def read_local(self, *parts):
        return open(os.path.join(self.dir, *parts), "rb").read()

    def test_dump_then_write_top(self):
        r = self.run_sh("dump")
        self.assertEqual(r.returncode, 0, r.stderr)
        self.assertEqual(self.read_local("hw", "top-4m.bin"), self.top)
        self.assertEqual(self.read_local("hw", "bottom-8m.bin"), self.bot)
        self.assertIn("top-4m.bin", r.stdout)       # sha256sum

        rom = bytes((i * 3) & 0xFF for i in range(4 * 1024 * 1024))
        open(os.path.join(self.dir, "build", "0xboot.rom"), "wb").write(rom)
        r = self.run_sh("write-top")
        self.assertEqual(r.returncode, 0, r.stderr)
        self.assertEqual(self.store_file("top"), rom)
        self.assertEqual(self.store_file("bottom"), self.bot)

    def test_write_top_refuses_without_dump(self):
        rom = b"\x11" * (4 * 1024 * 1024)
        open(os.path.join(self.dir, "build", "0xboot.rom"), "wb").write(rom)
        r = self.run_sh("write-top")
        self.assertNotEqual(r.returncode, 0)
        self.assertIn("run dump first", r.stderr)
        self.assertEqual(self.store_file("top"), self.top)

    def test_write_top_rejects_wrong_size(self):
        r = self.run_sh("dump")
        self.assertEqual(r.returncode, 0, r.stderr)
        open(os.path.join(self.dir, "build", "0xboot.rom"), "wb").write(b"\x22" * 1024)
        r = self.run_sh("write-top")
        self.assertNotEqual(r.returncode, 0)
        self.assertIn("not 4 MB", r.stderr)
        self.assertEqual(self.store_file("top"), self.top)

    def test_dump_mismatch_fails(self):
        r = self.run_sh("dump", env=dict(self.env, FAKE_FLAKY="1"))
        self.assertNotEqual(r.returncode, 0)
        self.assertIn("reads differ", r.stderr)

    def test_restore_top(self):
        r = self.run_sh("dump")
        self.assertEqual(r.returncode, 0, r.stderr)
        open(os.path.join(self.store, "top.img"), "wb").write(b"\x00" * (4 * 1024 * 1024))
        r = self.run_sh("restore-top")
        self.assertEqual(r.returncode, 0, r.stderr)
        self.assertEqual(self.store_file("top"), self.top)

    def test_read_top(self):
        r = self.run_sh("read-top", "after.bin")
        self.assertEqual(r.returncode, 0, r.stderr)
        self.assertEqual(self.read_local("after.bin"), self.top)

    def test_split_join(self):
        img = bytes((i * 11) & 0xFF for i in range(12 * 1024 * 1024))
        open(os.path.join(self.dir, "full.bin"), "wb").write(img)
        r = self.run_sh("split", "full.bin", "out")
        self.assertEqual(r.returncode, 0, r.stderr)
        bot = self.read_local("out", "bottom-8m.rom")
        top = self.read_local("out", "top-4m.rom")
        self.assertEqual(bot, img[:8 * 1024 * 1024])
        self.assertEqual(top, img[8 * 1024 * 1024:])
        os.makedirs(os.path.join(self.dir, "hw"))
        shutil.copy(os.path.join(self.dir, "out", "bottom-8m.rom"),
                    os.path.join(self.dir, "hw", "bottom-8m.bin"))
        shutil.copy(os.path.join(self.dir, "out", "top-4m.rom"),
                    os.path.join(self.dir, "hw", "top-4m.bin"))
        r = self.run_sh("join")
        self.assertEqual(r.returncode, 0, r.stderr)
        self.assertEqual(self.read_local("hw", "full-12m.bin"), img)


if __name__ == "__main__":
    unittest.main()
