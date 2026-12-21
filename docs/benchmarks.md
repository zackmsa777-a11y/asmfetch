# Measuring asmfetch

For an occasional terminal command, measure the whole process. For an interactive Bash or PowerShell session, measure the cost of loading the module and the time for later calls separately.

## Bash on Linux ARM64

Bash 5.3.9 timed full, colored reports on an Ubuntu ARM64 VM with two available CPUs. Output went to an 80-column SSH pseudo-terminal. Each mode had 101 samples. Bash recorded six decimal places in seconds. The timing includes the terminal write and excludes rendering on the client display.

| Operation | Median | 95th percentile | Under 0.5 ms |
| --- | ---: | ---: | ---: |
| 1.3.0 loaded Bash builtin | 0.097 ms | 0.139 ms | 101/101 |
| 1.3.0 load and first report | 0.119 ms | 0.149 ms | 101/101 |
| 1.3.0 executable | 0.613 ms | 0.743 ms | 0/101 |
| 1.2.0 executable | 0.607 ms | 0.738 ms | 0/101 |

Process startup dominated the standalone results. The two executables had similar timings. The builtin avoids starting a process and still collects live data every time. In another 100 calls, Bash displayed `real 0m0.000s` for the loaded builtin every time. This is rounding to millisecond precision. Scheduling and terminal load can change the result.

Run this in Bash from the extracted directory. The subshell keeps the timing format and the builtin local to the experiment.

```bash
(
    TIMEFORMAT='real %6R s'
    time { enable -f ./asmfetch.so asmfetch && asmfetch; }
    time asmfetch
    time ./asmfetch
)
```

The measurements above alternated the order of the three warmed commands after one warmup each. For the load test, the shell unloaded the builtin after each report with `enable -d asmfetch`. To see the default output, omit the `TIMEFORMAT` assignment. Older Bash versions may show fewer fractional digits.

## Standalone Linux ARM64 with output redirected

These measurements come from an Ubuntu ARM64 virtual machine with two available CPUs. Each row includes Python subprocess overhead, startup and exit. The harness sent stdout to `/dev/null`, warmed up each command five times, then rotated the command order over 200 rounds.

| Command | Median | 95th percentile |
| --- | ---: | ---: |
| asmfetch 1.2.0, version only | 0.276 ms | 0.361 ms |
| asmfetch 1.2.0, fast | 0.279 ms | 0.376 ms |
| asmfetch 1.2.0, full | 0.308 ms | 0.378 ms |
| Fastfetch 2.57.1, essential fields | 1.344 ms | 1.539 ms |

The median for Fastfetch divided by the median for `asmfetch --fast` was **4.82×** on this VM. Both displayed identity, OS, kernel, uptime, CPU and memory. The formatting and CPU details differ. The comparison disabled Fastfetch configuration, color and logo, and selected `title:os:kernel:uptime:cpu:memory`. The full asmfetch row includes additional device and disk queries. Timings vary with hardware, kernel, system load and the fields selected.

To reproduce this from the project root, put Fastfetch on your `PATH` or omit `--fastfetch` to measure asmfetch alone.

```sh
./linux/build.sh
python3 tools/bench.py --fastfetch -n 200
./linux/asmfetch --plain --bench
./linux/asmfetch --plain --fast --bench
```

The last two commands isolate collection and formatting. The median of seven 512-report batches was **30.57 µs** for full and **16.01 µs** for fast. These internal measurements exclude launching a process and writing its output.

## One Windows x64 example

A Windows 11 x64 laptop with six physical cores and twelve logical processors produced the following times. Each value is the median of 100 plain-text calls after 10 warmups, in milliseconds. The harness captured the output into a PowerShell variable and alternated the order each round.

| Operation | Windows PowerShell 5.1 | PowerShell 7.7 |
| --- | ---: | ---: |
| Standalone EXE | 9.979 | 12.019 |
| Standalone EXE, fast | 9.699 | 11.467 |
| Loaded module | 0.185 | 0.129 |
| Loaded module, fast | 0.164 | 0.118 |
| Loaded module, forced refresh | 0.534 | 0.516 |
| Direct full method | 0.043 | 0.050 |
| Direct fast method | 0.016 | 0.031 |

Windows PowerShell 5.1 ran in a normal user session. PowerShell 7.7 ran in a sandbox. Compare operations within each column. These measurements include command dispatch and string capture. They exclude shell startup and screen drawing.

The module has an upfront cost. In this run, import took 9.14 ms in Windows PowerShell 5.1 and 4.94 ms in PowerShell 7.7. The first full call took another 4.32 ms and 4.70 ms respectively. Later calls avoid process startup while refreshing live usage. The forced-refresh row also reloads hardware identity and the drive handle.

## Reproduce the Windows measurements

[Build the project](../CONTRIBUTING.md) and open a new 64-bit PowerShell session in its root.

```powershell
.\tools\bench-shell.ps1 -Samples 100 -Csv .\results.csv
python .\tools\bench.py -n 100
```

The first script measures shell commands and direct methods. Use a new filename for each run. You can add `-Baseline C:\path\to\asmfetch.exe` to include a previous build.

The Python harness launches a fresh EXE for every sample with stdout sent to NUL. It also times `--version` to estimate startup overhead. The two scripts exercise different output paths, so expect different values.

## Isolate collection and rendering on Windows

```powershell
.\asmfetch.exe --plain --bench
.\asmfetch.exe --plain --fast --bench
Import-Module .\AsmFetch.dll
asmfetch -Plain -Bench
asmfetch -Plain -Bench -Refresh
```

Each internal benchmark averages 512 reports after one warmup. The EXE runs the native collector and renderer. The module includes creation of the managed result string and follows its usual refresh policy. Neither timer includes printing, starting the program or invoking the command from the shell. Keep those differences in mind when comparing tools.
