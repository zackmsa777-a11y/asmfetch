"""Exercise the native Linux binary against the running kernel and a real PTY."""

import errno
import fcntl
import os
import pty
import re
import struct
import subprocess
import sys
import termios
import unittest
from pathlib import Path

EXE = Path(__file__).resolve().with_name("asmfetch")
MODULE = EXE.with_suffix(".so")
ENV = {"USER": "tester", "LOGNAME": "login", "SHELL": "/bin/demo"}
ANSI = re.compile(r"\x1b\[[0-9;]*m")
BUILTIN = "--builtin" in sys.argv
if BUILTIN:
    sys.argv.remove("--builtin")
    COMMAND = ["bash", "--noprofile", "--norc", "-c",
               'enable -f "$0" asmfetch && asmfetch "$@"', MODULE]
else:
    COMMAND = [EXE]


def run(*args, **env):
    return subprocess.check_output(
        [*COMMAND, *args], env={**ENV, **env}, timeout=5, encoding="utf-8"
    )


def terminal(width, *args, **env):
    master, slave = pty.openpty()
    try:
        size = struct.pack("HHHH", 24, width, 0, 0)
        fcntl.ioctl(slave, termios.TIOCSWINSZ, size)
        subprocess.run([*COMMAND, *args], stdout=slave, env={**ENV, **env},
                       check=True, timeout=5)
    finally:
        os.close(slave)
    data = bytearray()
    try:
        while True:
            try:
                chunk = os.read(master, 4096)
            except OSError as exc:
                if exc.errno == errno.EIO:
                    break
                raise
            if not chunk:
                break
            data.extend(chunk)
    finally:
        os.close(master)
    return data.decode("utf-8").replace("\r\n", "\n")


def read_uptime():
    return float(Path("/proc/uptime").read_text().split()[0])


class LinuxTests(unittest.TestCase):
    def test_kernel_and_resources(self):
        start = read_uptime()
        lines = run().splitlines()
        end = read_uptime()
        self.assertEqual(lines[0], "tester@" + os.uname().nodename)
        fields = {line[:10].strip(): line[10:].strip() for line in lines[1:]}
        self.assertEqual(fields["Kernel"], os.uname().release)
        self.assertTrue(fields["OS"].endswith(" " + os.uname().machine))
        self.assertTrue(fields["CPU"])
        self.assertEqual(fields["Threads"], f"{len(os.sched_getaffinity(0))} available")
        self.assertEqual(fields["Shell"], "demo")
        factors = {"d": 86400, "h": 3600, "m": 60, "s": 1}
        uptime = sum(int(s[:-1]) * factors[s[-1]] for s in fields["Uptime"].split())
        self.assertLessEqual(start - 1, uptime)
        self.assertLessEqual(uptime, end + 1.1)

        mem = Path("/proc/meminfo").read_text().splitlines()
        total_kib = int(next(line.split()[1] for line in mem if line.startswith("MemTotal:")))
        fs = os.statvfs("/")
        for key, gib in [("Memory", total_kib / 2**20),
                         ("Disk /", fs.f_blocks * fs.f_frsize / 2**30)]:
            text = fields[key]
            self.assertRegex(text, r"^\d+%  \d+\.\d / \d+\.\d GiB$")
            pct, used, _, total, _ = text.split()
            self.assertLessEqual(int(pct[:-1]), 100)
            self.assertLessEqual(float(used), float(total))
            self.assertAlmostEqual(float(total), gib, delta=0.051)

    def test_affinity(self):
        cpus = os.sched_getaffinity(0)
        try:
            os.sched_setaffinity(0, {min(cpus)})
            self.assertIn("Threads   1 available\n", run("-f"))
        finally:
            os.sched_setaffinity(0, cpus)

    def test_options(self):
        self.assertIn("Linux " + os.uname().machine, run("-v"))
        self.assertIn("--bench", run("--help"))
        for args in [[], ["-f", "-p"], ["--plain", "--color"]]:
            text = run(*args)
            self.assertNotRegex(text, r"[\x1b█░▀]|o_o")
            self.assertIn("Memory", text)
        fast = run("--fast")
        self.assertNotRegex(fast, r"(?m)^(Host|DRM|Disk /|Battery|Shell) ")
        self.assertRegex(run("--bench"), r"full  [1-9]\d* ns/run")
        self.assertRegex(run("-f", "--bench"), r"fast  [1-9]\d* ns/run")
        bad = subprocess.run([*COMMAND, "--faster"], capture_output=True, env=ENV, timeout=5)
        self.assertEqual(bad.returncode, 2)
        self.assertFalse(bad.stdout)
        self.assertIn(b"--help", bad.stderr)

    def test_terminal(self):
        wide = terminal(80)
        self.assertIn("\x1b[", wide)
        self.assertIn("o_o", wide)
        self.assertIn("▀", wide)
        rows = ANSI.sub("", wide).splitlines()
        self.assertEqual([row[23:].split()[0] for row in rows[2:7]],
                         ["OS", "Kernel", "Uptime", "CPU", "Threads"])
        self.assertRegex(terminal(79, "--no-color"), r"[█░]{12}")
        self.assertNotIn("o_o", terminal(79))
        self.assertNotRegex(terminal(50), r"[█░]")
        self.assertNotIn("\x1b", terminal(90, NO_COLOR="1"))
        self.assertIn("\x1b", run("--color", NO_COLOR="1"))
        self.assertNotIn("o_o", run("--no-logo", "--color"))
        self.assertNotIn("\x1b", run("--no-color", "--color"))

    def test_environment(self):
        self.assertTrue(run(USER="").startswith("login@"))
        self.assertTrue(run(USER="", LOGNAME="").startswith(f"uid {os.getuid()}@"))
        self.assertNotIn("\x1b", run(USER="a\x1b[31m", SHELL="/bin/b\x1b"))
        self.assertTrue(run(USER="é" * 200).startswith("é" * 63 + "@"))
        self.assertTrue(run(USER="🎵" * 50).startswith("🎵" * 31 + "@"))
        self.assertNotIn("\x9b", run(USER="\x9b31m"))
        self.assertTrue(run(USER=b"a\xed\xa0\x80").startswith("a???@"))
        self.assertNotIn("injected", run(USER="a\ninjected"))

    @unittest.skipUnless(BUILTIN, "requires --builtin")
    def test_shell_lifetime(self):
        # Command substitution would run in a subshell and hide leaked state.
        script = r"""
            set -eu
            enable -f "$0" asmfetch
            type -t asmfetch
            asmfetch -f --color
            USER=second SHELL=/bin/changed asmfetch --plain
            if asmfetch --invalid; then exit 10; else test "$?" = 2; fi
            if asmfetch >/dev/full; then exit 11; else test "$?" = 1; fi
            for ((i=0; i<100; i++)); do asmfetch --fast >/dev/null; done
            asmfetch -p
            enable -d asmfetch
            enable -f "$0" asmfetch
            asmfetch -v
            enable -d asmfetch
            echo survived
        """
        result = subprocess.run(
            ["bash", "--noprofile", "--norc", "-c", script, MODULE], env=ENV,
            capture_output=True, timeout=5, check=True, text=True,
        )
        self.assertTrue(result.stdout.startswith("builtin\n"))
        styled, plain = result.stdout.split("second@", 1)
        self.assertIn("\x1b", styled)
        self.assertNotIn("\x1b", plain)
        self.assertIn("Shell     changed\n", plain)
        self.assertIn("Disk /", plain)
        self.assertIn("tester@", plain)
        self.assertIn("Shell     demo\n", plain)
        self.assertIn("--help", result.stderr)
        self.assertTrue(plain.endswith("(Bash builtin)\nsurvived\n"))


if __name__ == "__main__":
    unittest.main(verbosity=2)
