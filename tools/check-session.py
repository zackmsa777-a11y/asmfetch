"""Exercise the in-process assembly ABI on Windows x64. Standard library only."""
import concurrent.futures
import ctypes as c
from pathlib import Path
import re
import subprocess
import time
import unittest

HERE = Path(__file__).resolve().parents[1]
CORE = c.WinDLL(str(HERE / "AsmFetchCore.dll"))
READ = CORE.AsmFetchW
READ.argtypes = [c.c_uint32, c.c_void_p, c.c_uint32, c.c_uint32]
READ.restype = c.c_uint32
FULL, FAST, FRESH, COLOR, VERSION = 2, 3, 258, 16, 128


def read(flags=FULL, columns=120):
    text = c.create_unicode_buffer(8192)
    count = READ(flags, text, len(text), columns)
    if not count or count * 2 != len(text.value.encode("utf-16le")):
        raise AssertionError("Bad UTF-16 length")
    return text.value


def fixed_fields(text):
    # In a colored row the label is preceded by the final "m" of a VT
    # sequence. Match the label after stripping colors, retain original rows
    # so the comparison still catches unintended changes to styling.
    return [
        line for line in text.splitlines()
        if not re.search(r"\b(?:Uptime |Memory |Disk [A-Z]:|Battery )",
                         re.sub(r"\x1b\[[0-9;]*m", "", line))
    ]


class SessionChecks(unittest.TestCase):
    def test_buffer_limits(self):
        guard = c.create_unicode_buffer("ABCDEFG")
        self.assertEqual(0, READ(FULL, None, 99, 120))
        self.assertEqual(0, READ(FULL, guard, 0, 120))
        self.assertEqual("ABCDEFG", guard.value)
        self.assertEqual(0, READ(COLOR, guard, 2, 120))
        self.assertEqual("\x00BCDEFG\x00", guard[:])
        value = read(VERSION)
        exact = c.create_unicode_buffer(len(value)+1)
        self.assertEqual(len(value), READ(VERSION, exact, len(exact), 120))
        self.assertEqual(value, exact.value)

    def test_alternating_modes(self):
        for args, flags in [([], FULL), (["-f"], FAST), (["--color"], COLOR),
                            (["--color","-f"], COLOR+1), ([], FRESH), (["-f"], FAST)]:
            baseline = subprocess.check_output([str(HERE/"asmfetch.exe"), *args]).decode("utf8")
            self.assertEqual(fixed_fields(read(flags)), fixed_fields(baseline))
        self.assertNotIn("\x1b", read(FAST))
        self.assertNotIn("physical", read(FAST))
        self.assertIn("physical", read(FULL))

    def test_width_reset(self):
        self.assertIn("\u2588", read(COLOR, 100).splitlines()[2])
        self.assertNotIn("\u2588", read(COLOR, 79).splitlines()[2])
        self.assertNotRegex(read(0, 50), r"[\u2580-\u2591]")
        self.assertNotIn("\x1b", read(0, 100))
        self.assertIn("\x1b", read(COLOR, 100))

    def test_live_usage(self):
        def seconds():
            value = read(FULL)
            self.assertRegex(value, r"(?m)^Disk [A-Z]: +\d+% +[\d.]+ / [\d.]+ GiB")
            self.assertRegex(value, r"(?m)^Memory +\d+%")
            return re.search(r"(?m)^Uptime +(.+)", value).group(1)
        previous = seconds()
        time.sleep(1.05)
        self.assertNotEqual(previous, seconds())

    def test_concurrent_requests(self):
        patterns = [FULL, FAST, VERSION, COLOR, COLOR+1, FRESH, 259, 4]
        expected = {flag: fixed_fields(read(flag)) for flag in patterns}

        def worker(seed):
            for i in range(160):
                mode = patterns[(seed+i) % len(patterns)]
                self.assertEqual(expected[mode], fixed_fields(read(mode)))

        with concurrent.futures.ThreadPoolExecutor(max_workers=8) as pool:
            list(pool.map(worker, range(8)))

    def test_single_drive_handle(self):
        k = c.WinDLL("kernel32")
        def handles():
            count = c.c_uint32()
            self.assertTrue(k.GetProcessHandleCount(c.c_void_p(-1), c.byref(count)))
            return count.value
        read(FRESH)
        before = handles()
        for _ in range(128):
            read(FRESH)
        self.assertLessEqual(handles(), before + 1)


if __name__ == "__main__":
    unittest.main(verbosity=2)
