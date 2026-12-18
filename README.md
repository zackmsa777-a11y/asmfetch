<p align="center">
  <img src="docs/mark.svg" width="78" alt="">
</p>
<h1 align="center">asmfetch</h1>
<p align="center">
  A 10 KiB system summary for Windows x64, written in assembly.
</p>
<p align="center">
  <a href="https://github.com/zackmsa777-a11y/asmfetch/actions/workflows/windows.yml"><img src="https://github.com/zackmsa777-a11y/asmfetch/actions/workflows/windows.yml/badge.svg?branch=main" alt="Windows build and tests"></a>
  <a href="https://github.com/zackmsa777-a11y/asmfetch/releases/latest"><img src="https://img.shields.io/github/v/release/zackmsa777-a11y/asmfetch?color=4187de" alt="Latest release"></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-Apache--2.0-7762ce" alt="Apache 2.0 license"></a>
</p>
<p align="center">
  <a href="https://github.com/zackmsa777-a11y/asmfetch/releases/latest/download/asmfetch.exe"><strong>Download EXE</strong></a>
  &nbsp; · &nbsp;
  <a href="https://github.com/zackmsa777-a11y/asmfetch/releases/latest/download/asmfetch-win64.zip"><strong>Windows bundle</strong></a>
  &nbsp; · &nbsp;
  <a href="docs/benchmarks.md">Benchmarks</a>
  &nbsp; · &nbsp;
  <a href="CONTRIBUTING.md">Build from source</a>
</p>

![Illustrative asmfetch output with a gradient Windows mark, hardware details and live resource bars](docs/terminal.png)

## Quick start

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

- Windows edition and build, computer model, uptime, CPU, core counts and up to four distinct graphics adapter names.
- Live memory, Windows volume usage and battery status when available. Fast mode keeps the essential fields and skips the drive, battery and hardware registry queries.
- Automatic layout for narrow terminals, support for `NO_COLOR`, and plain UTF-8 from the EXE when redirected.

## Options

| EXE | PowerShell | Effect |
| --- | --- | --- |
| `--fast`, `-f` | `-Fast` | Show identity, OS, kernel, uptime, CPU, logical processors and memory. |
| `--plain`, `-p` | `-Plain` | Remove the logo, color, bars and palette. |
| `--no-logo` | `-NoLogo` | Hide the Windows mark. |
| `--no-color` | `-NoColor` | Turn off ANSI color. |
| `--color` | `-Color` | Request styled output even when redirected. |
| Every launch | `-Refresh` | Reread hardware details and reopen the drive handle. |
| `--bench` | `-Bench` | Time 512 internal reports, excluding startup and terminal output. |
| `--version`, `-v` | `-Version` | Print the version. |
| `--help`, `-h` | `-Help` | List available options. |

## How fast is it?

On one Windows 11 x64 laptop, a full plain-text report took **0.185 ms** from the loaded module and **9.979 ms** from the standalone EXE in Windows PowerShell 5.1. These are medians from 100 calls with output captured. The initial import and first call together took 13.46 ms. [See the methodology and reproduce the measurements](docs/benchmarks.md).

## Under the hood

The [collector](src/snapshot.inc) reads CPUID, Windows APIs and read-only registry values. The [renderer](src/display.inc) formats a single buffer with SSE2 and a normal console launch writes it in one operation. The EXE uses no C runtime or helper processes.

The [PowerShell adapter](src/PowerShell.cs) passes arguments to the [native library](src/session.inc). Each full call checks uptime, memory, disk and battery again. The module reuses CPU and kernel identity for the session and refreshes other hardware details on the first full call after 60 seconds. Use `-Refresh` to force a fresh read.

For scripts, these methods return a single plain-text string after module import.

```powershell
[AsmFetch.Report]::Full()
[AsmFetch.Report]::Fast()
[AsmFetch.Report]::Fresh()
```

## Development

Build on Windows with Visual Studio C++ x64 tools and a Windows SDK.

```powershell
.\src\build.cmd
python .\tools\check.py
python .\tools\check-session.py
.\tools\check-shell.ps1
```

[Contributing](CONTRIBUTING.md) · [Release history](CHANGELOG.md) · [Apache License 2.0](LICENSE)
