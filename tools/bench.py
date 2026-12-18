"""Measure complete launches separately from the native snapshot loop."""

import argparse
import os
import re
import shutil
import statistics
import subprocess
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
EXE = ROOT / ("asmfetch.exe" if os.name == "nt" else "linux/asmfetch")
MODES = {"version": ["--version"], "fast": ["--fast"], "full": []}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("-n", type=int, default=100, help="launches per mode")
    parser.add_argument("--fastfetch", action="store_true",
                        help="also measure Fastfetch with the essential fields")
    options = parser.parse_args()
    if options.n < 10:
        parser.error("use at least 10 launches per mode")
    commands = [(name, [str(EXE), *args]) for name, args in MODES.items()]
    if options.fastfetch:
        ff = shutil.which("fastfetch")
        if not ff:
            parser.error("fastfetch is missing from PATH")
        print(subprocess.check_output([ff, "--version"], text=True).strip())
        commands.append(("fastfetch", [ff, "--config", "none", "--pipe", "true",
                                       "--logo", "none", "--structure",
                                       "title:os:kernel:uptime:cpu:memory"]))
    print(f"{EXE.name}   {EXE.stat().st_size:,} bytes")
    print(f"Fresh process, stdout to {os.devnull}, includes Python subprocess overhead")
    print(f"{options.n} measured launches per mode after 5 warmups each")
    timings = {name: [] for name, _ in commands}
    with open(os.devnull, "wb") as sink:
        for i in range(5 + options.n):
            # Vary ordering between rounds to spread out scheduling noise.
            for name, command in commands:
                start = time.perf_counter_ns()
                subprocess.run(command, stdout=sink, check=True)
                stop = time.perf_counter_ns()
                if i >= 5:
                    timings[name].append((stop - start) / 1_000_000)
            commands.append(commands.pop(0))
    print("               median       p95")
    for name, values in timings.items():
        p95 = sorted(values)[(95 * len(values) - 1) // 100]
        print(f"  {name:<10} {statistics.median(values):7.3f} ms {p95:7.3f} ms")
    if options.fastfetch:
        ratio = statistics.median(timings["fastfetch"]) / statistics.median(timings["fast"])
        print(f"  Essential fields, Fastfetch / asmfetch --fast median: {ratio:.2f}x")
    print("\nCollection and formatting only, plain text")
    print("Median of 7 batches, each averaging 512 fresh snapshots")
    for name in ("fast", "full"):
        ns = []
        for _ in range(7):
            output = subprocess.check_output([str(EXE), "--bench", *MODES[name]])
            ns.append(int(re.search(rb"(\d+) ns/run", output)[1]))
        print(f"  {name:<10} {statistics.median(ns) / 1000:7.3f} us")


if __name__ == "__main__":
    main()
