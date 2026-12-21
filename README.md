<p align="center">
  <img src="docs/mark.svg" width="78" alt="">
</p>
<h1 align="center">asmfetch</h1>
<p align="center">
  A tiny system summary for Linux and Windows, written in assembly.
</p>
<p align="center">
  <a href="https://github.com/zackmsa777-a11y/asmfetch/actions/workflows/linux.yml"><img src="https://github.com/zackmsa777-a11y/asmfetch/actions/workflows/linux.yml/badge.svg?branch=main" alt="Linux builds and tests"></a>
  <a href="https://github.com/zackmsa777-a11y/asmfetch/actions/workflows/windows.yml"><img src="https://github.com/zackmsa777-a11y/asmfetch/actions/workflows/windows.yml/badge.svg?branch=main" alt="Windows build and tests"></a>
  <a href="https://github.com/zackmsa777-a11y/asmfetch/releases/latest"><img src="https://img.shields.io/github/v/release/zackmsa777-a11y/asmfetch?color=4187de" alt="Latest release"></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-Apache--2.0-7762ce" alt="Apache 2.0 license"></a>
</p>
<p align="center">
  <a href="https://github.com/zackmsa777-a11y/asmfetch/releases/latest/download/asmfetch-linux-x86_64.tar.gz"><strong>Linux x86-64</strong></a>
  &nbsp; · &nbsp;
  <a href="https://github.com/zackmsa777-a11y/asmfetch/releases/latest/download/asmfetch-linux-aarch64.tar.gz"><strong>Linux ARM64</strong></a>
  &nbsp; · &nbsp;
  <a href="https://github.com/zackmsa777-a11y/asmfetch/releases/latest/download/asmfetch.exe"><strong>Windows EXE</strong></a>
  &nbsp; · &nbsp;
  <a href="https://github.com/zackmsa777-a11y/asmfetch/releases/latest/download/asmfetch-win64.zip"><strong>Windows bundle</strong></a>
</p>

[Quick start](#quick-start) · [Options](#options) · [Benchmarks](docs/benchmarks.md) · [Build from source](CONTRIBUTING.md) · [SHA-256 checksums](https://github.com/zackmsa777-a11y/asmfetch/releases/latest/download/SHA256SUMS.txt)

## Quick start

### Linux

Run these commands in an empty directory on an x86-64 or ARM64 Linux machine. The archive name matches the output of `uname -m` (`x86_64` or `aarch64`). Each executable is under 8 KiB and uses Linux system calls directly.

```sh
archive="asmfetch-linux-$(uname -m).tar.gz"
curl -fLO "https://github.com/zackmsa777-a11y/asmfetch/releases/latest/download/$archive"
tar -xzf "$archive"
./asmfetch
```

**For the fastest calls in Bash**, load the included `asmfetch.so` once per shell. From the extracted directory, run

```bash
enable -f ./asmfetch.so asmfetch
time asmfetch
```

The builtin prints a fresh, full report without starting another process. Use `type asmfetch` to check which version is active and `enable -d asmfetch` to unload it. The module requires Bash with loadable builtins enabled. It makes no profile changes.

`./asmfetch` always runs the standalone executable. It works independently of the module. For a per-user install of the executable, run `install -Dm755 asmfetch "$HOME/.local/bin/asmfetch"` and make sure `~/.local/bin` is in your `PATH`.

Use `--fast` on either command for a shorter report.

```text
         .--.          dev@workstation
        |o_o |         ────────────────────
        |:_/ |         OS        Ubuntu 24.04 LTS x86_64
       //   \ \        Kernel    6.8.0-31-generic
      (|     | )       Uptime    2h 11m 4s
     /'\_   _/`\       CPU       AMD Ryzen 7 7700
     \___)=(___/       Threads   16 available
                       Memory    ███░░░░░░░░░  25%  7.8 / 31.2 GiB
```

### Windows x64

![Illustrative asmfetch output with a gradient Windows mark, hardware details and live resource bars](docs/terminal.png)

**For a single report**, download [asmfetch.exe](https://github.com/zackmsa777-a11y/asmfetch/releases/latest/download/asmfetch.exe) and run it from a terminal. It uses Windows system libraries and requires no installer or administrator access.

```powershell
.\asmfetch.exe
.\asmfetch.exe --fast
.\asmfetch.exe --plain > system.txt
```

**For repeated calls**, extract the [Windows bundle](https://github.com/zackmsa777-a11y/asmfetch/releases/latest/download/asmfetch-win64.zip). Open `Ultra.cmd` or run the following in a 64-bit PowerShell window from the extracted folder.

```powershell
Import-Module .\AsmFetch.dll
asmfetch
asmfetch -Fast
asmfetch -Refresh
```

The module loads the same assembly engine into the current session. Keep `AsmFetch.dll` and `AsmFetchCore.dll` together. Nothing edits your profile or runs in the background.

> [!TIP]
> Use `View.cmd` for a double-click preview. Before sharing a screenshot, check the first line for your account and computer names.

## What you get

- **Both platforms** show your user and machine names, OS, kernel, uptime, CPU and live memory. The layout adapts to narrow terminals, respects `NO_COLOR` and switches to plain UTF-8 when you redirect output.
- **Linux** counts the logical CPUs available to the process. Full reports add root filesystem usage, the machine model, the first DRM device's driver, the shell from `$SHELL` and battery capacity when available. On systems without a recognized CPU model, the CPU line falls back to the architecture.
- **Windows** shows the Windows edition and build, core counts, computer model, up to four graphics adapter names, system volume usage and battery status when available.

## Options

| CLI or Bash builtin | PowerShell | Effect |
| --- | --- | --- |
| `--fast`, `-f` | `-Fast` | Show identity, OS, kernel, uptime, CPU, logical processors and memory. |
| `--plain`, `-p` | `-Plain` | Remove the logo, color, bars and palette. |
| `--no-logo` | `-NoLogo` | Hide the penguin or Windows mark. |
| `--no-color` | `-NoColor` | Turn off ANSI color. |
| `--color` | `-Color` | Request styled output even when redirected. |
| Every call | `-Refresh` | Reread hardware details. The Windows module also reopens the drive handle. |
| `--bench` | `-Bench` | Time 512 internal reports, excluding startup and terminal output. |
| `--version`, `-v` | `-Version` | Print the version. |
| `--help`, `-h` | `-Help` | List available options. |

## How fast is it?

On a **Linux ARM64** VM, Bash timed the full, colored report at **0.097 ms** from the loaded builtin and **0.613 ms** from the executable. Loading the module and running the first report together took **0.119 ms**. These are medians of 101 calls per mode with output going to a terminal. [See how the timings were measured](docs/benchmarks.md).

On one Windows 11 x64 laptop, a full plain-text report took **0.185 ms** from the loaded module and **9.979 ms** from the standalone EXE in Windows PowerShell 5.1. These are medians from 100 calls with output captured. The initial import and first call together took 13.46 ms. [See the methodology and reproduce the measurements](docs/benchmarks.md).

## Under the hood

The [Linux collector](linux/main.inc) uses `uname`, `sysinfo`, `sched_getaffinity`, `statfs` and bounded reads of OS, procfs and sysfs files. Memory usage is total minus available memory, with free memory as a fallback. Disk usage is total minus free blocks. The [x86-64](linux/x86_64.s) and [AArch64](linux/aarch64.s) entry points share a [renderer](linux/display.inc) and write the report from one buffer. The standalone executable needs no dynamic loader, libc or helper processes. The optional [Bash builtin](linux/bash.inc) calls the same engine with the current shell’s arguments and variables.

The [Windows collector](src/snapshot.inc) reads CPUID, Windows APIs and read-only registry values. The [renderer](src/display.inc) formats a single buffer with SSE2 and a normal console launch writes it in one operation. The 10 KiB EXE uses no C runtime or helper processes.

The [PowerShell adapter](src/PowerShell.cs) passes arguments to the [native library](src/session.inc). Each full call checks uptime, memory, disk and battery again. The module reuses CPU and kernel identity for the session and refreshes other hardware details on the first full call after 60 seconds. Use `-Refresh` to force a fresh read.

For scripts, these methods return a single plain-text string after module import.

```powershell
[AsmFetch.Report]::Full()
[AsmFetch.Report]::Fast()
[AsmFetch.Report]::Fresh()
```

## Development

Build on Linux with GNU binutils. Python 3 is only needed for tests and benchmarks.

```sh
./linux/build.sh
./linux/asmfetch
python3 linux/test.py
python3 linux/test.py --builtin
```

Build on Windows with Visual Studio C++ x64 tools and a Windows SDK.

```powershell
.\src\build.cmd
python .\tools\check.py
python .\tools\check-session.py
.\tools\check-shell.ps1
```

[Contributing](CONTRIBUTING.md) · [Release history](CHANGELOG.md) · [Apache License 2.0](LICENSE)
