"""Native executable checks. Run with Python 3 on Windows x64."""

import ctypes
import os
import re
import shutil
import subprocess
import sys
import unittest
import winreg
from pathlib import Path

EXE = Path(__file__).resolve().parents[1] / "asmfetch.exe"
SGR = re.compile(r"\x1b\[[0-9;]*m")
KERNEL = ctypes.WinDLL("kernel32")
KERNEL.GetTickCount64.restype = ctypes.c_ulonglong


def reg_value(key, name):
    try:
        with winreg.OpenKey(winreg.HKEY_LOCAL_MACHINE, key) as handle:
            return winreg.QueryValueEx(handle, name)[0]
    except OSError:
        return None


def fetch(*args, user=None):
    env = os.environ.copy()
    if user is not None:
        env["USERNAME"] = user
    child = subprocess.run(
        [str(EXE), *args], env=env, capture_output=True, check=True, timeout=15
    )
    if child.stderr:
        raise AssertionError(child.stderr)
    return child.stdout.decode("utf-8")


class AsmfetchTests(unittest.TestCase):
    def test_snapshot(self):
        before = KERNEL.GetTickCount64() // 1000
        result = fetch()
        after = KERNEL.GetTickCount64() // 1000
        v = sys.getwindowsversion()
        self.assertIn(f"NT {v.major}.{v.minor}.{v.build}", result)
        self.assertIn(f"{KERNEL.GetActiveProcessorCount(0xffff)} logical", result)
        self.assertRegex(result, r"(?m)^CPU +\S")
        self.assertRegex(result, r"(?m)^OS +Windows")
        uptime = re.search(r"(?m)^Uptime +(.+)", result).group(1)
        seconds = sum(int(n) * {"d":86400, "h":3600, "m":60, "s":1}[unit]
                      for n, unit in re.findall(r"([0-9]+)([dhms])", uptime))
        self.assertLessEqual(before, seconds)
        self.assertLessEqual(seconds, after)

    def test_full_registry_fields(self):
        result = fetch("--plain")
        key = r"SOFTWARE\Microsoft\Windows NT\CurrentVersion"
        release, update = reg_value(key, "DisplayVersion"), reg_value(key, "UBR")
        if release:
            self.assertIn(release, result)
        if isinstance(update, int):
            self.assertIn(f".{sys.getwindowsversion().build}.{update}", result)
        for field in ("SystemManufacturer", "SystemProductName"):
            value = reg_value(r"HARDWARE\DESCRIPTION\System\BIOS", field)
            if value and len(value) < 128:
                self.assertIn(" ".join(value.split()), result)
        names = []
        try:
            with winreg.OpenKey(winreg.HKEY_LOCAL_MACHINE, r"HARDWARE\DEVICEMAP\VIDEO") as h:
                for i in range(min(64, winreg.QueryInfoKey(h)[1])):
                    _, path, kind = winreg.EnumValue(h, i)
                    prefix = "\\registry\\machine\\"
                    if kind != winreg.REG_SZ or not path.lower().startswith(prefix):
                        continue
                    if not path.endswith(r"\0000"):
                        continue
                    name = reg_value(path[len(prefix):], "DriverDesc")
                    if name and len(name) < 128 and name not in names:
                        names.append(name)
        except OSError:
            pass
        for name in names[:4]:
            self.assertIn("GPU       " + " ".join(name.split()), result)

    def test_usage(self):
        result = fetch("--plain")
        size_pat = r" +(\d+)% +([\d.]+) / ([\d.]+) GiB"
        mem = re.search("^Memory" + size_pat, result, re.MULTILINE)
        self.assertIsNotNone(mem)
        data = (ctypes.c_ulonglong * 8)(64)
        self.assertTrue(KERNEL.GlobalMemoryStatusEx(ctypes.byref(data)))
        self.assertAlmostEqual(float(mem[3]), data[1] / 2**30, delta=0.051)
        drive = re.search(r"^Disk ([A-Z]:)" + size_pat, result, re.MULTILINE)
        if drive:
            usage = shutil.disk_usage(drive[1] + "\\")
            self.assertAlmostEqual(float(drive[4]), usage.total / 2**30, delta=0.051)
        for percent, used, total in re.findall(size_pat, result):
            self.assertTrue(0 <= int(percent) <= 100)
            self.assertTrue(0 <= float(used) <= float(total))
            # Allow for independent rounding of two sizes and an integer percent.
            self.assertLessEqual(abs(float(used) - float(total)*int(percent)/100),
                                 0.11 + float(total)*0.005)

    def test_plain_and_fast(self):
        for args in [(), ("--plain",), ("--color", "-p"), ("-f",)]:
            data = fetch(*args)
            self.assertNotIn("\x1b", data)
            self.assertNotRegex(data, "[\u2500\u2580-\u2591\ufeff]")
            self.assertTrue(data.endswith("\r\n"))
            self.assertNotIn("\n", data.replace("\r\n", ""))
        fast = fetch("--fast")
        self.assertEqual(len(fast.splitlines()), 7)
        self.assertNotRegex(fast, "(?m)^(GPU|Host|Battery|Disk) ")
        self.assertNotIn("physical", fast)

    def test_styled_layout(self):
        for args, width in [((), 27), (("-f",), 19)]:
            styled = fetch("--color", *args)
            self.assertIn("\x1b[38;2;", styled)
            self.assertIn("\x1b[0m", styled)
            lines = SGR.sub("", styled).splitlines()
            self.assertEqual(lines[2].index("OS "), width)
            self.assertEqual(lines[1].index("\u2500"), width)
            self.assertEqual(lines[1].count("\u2500"), min(40, len(lines[0]) - width))
            self.assertIn("\u2588", lines[2][:width])
            self.assertNotIn("\x1b", fetch("--color", "--no-color", *args))
            no_logo = SGR.sub("", fetch("--color", "--no-logo", *args))
            self.assertTrue(no_logo.splitlines()[2].startswith("OS "))

    def test_unicode_and_bounds(self):
        user = "Zo\u00eb \u0633\u0644\u0627\u0645 \U0001f680"
        self.assertTrue(fetch("-f", user=user).startswith(user + "@"))
        self.assertTrue(fetch("-f", user="A"*127).startswith("A"*127 + "@"))
        for bad in ["", "A"*128, "B"*2048]:
            self.assertTrue(fetch("-f", user=bad).startswith("?@"))
        dirty = fetch("-f", user="  A\r\nB\x1b[32m   ")
        self.assertTrue(dirty.startswith("A B [32m@"))
        self.assertNotIn("\x1b", dirty)

    def test_arguments_and_errors(self):
        self.assertIn("--fast", fetch("--help"))
        self.assertIn("Windows x64", fetch("-v"))
        for bad in ["-wrong", "--ben", "--help!", "x"*2048, "--fast file"]:
            p = subprocess.run([str(EXE), bad], capture_output=True, timeout=10)
            self.assertEqual(p.returncode, 2)
            self.assertFalse(p.stdout)
            self.assertIn(b"--help", p.stderr)

    def test_benchmark(self):
        for args, mode in [((), "full"), (("--fast",), "fast")]:
            result = fetch("--bench", *args)
            self.assertRegex(result, mode + r" +[1-9]\d* ns/run")
            self.assertIn("512", result)


if __name__ == "__main__":
    unittest.main(verbosity=2)
