# Release history

## 1.3.0

- Added an optional Bash builtin to the [Linux x86-64](https://github.com/zackmsa777-a11y/asmfetch/releases/download/v1.3.0/asmfetch-linux-x86_64.tar.gz) and [Linux ARM64](https://github.com/zackmsa777-a11y/asmfetch/releases/download/v1.3.0/asmfetch-linux-aarch64.tar.gz) archives. Load it with `enable -f ./asmfetch.so asmfetch` and run `time asmfetch` for a full live report.
- Reduced the size of the Linux executables and reused memory across system calls. The renderer skips redundant color changes on blank cells.
- Added checks for repeated calls, changed shell variables, failed writes, invalid options and unloading the builtin.
- Included the Windows executable and PowerShell bundle in the [same release](https://github.com/zackmsa777-a11y/asmfetch/releases/tag/v1.3.0).

## 1.2.0

- Added standalone Linux executables for [x86-64](https://github.com/zackmsa777-a11y/asmfetch/releases/download/v1.2.0/asmfetch-linux-x86_64.tar.gz) and [ARM64](https://github.com/zackmsa777-a11y/asmfetch/releases/download/v1.2.0/asmfetch-linux-aarch64.tar.gz). Both use direct system calls and fit in 8 KiB each.
- Added CPU affinity, root filesystem usage, live memory, optional device information and an adaptive penguin layout. Linux supports the same CLI flags as Windows.
- Added native CI tests and archive checks for both Linux targets. The [benchmark harness](docs/benchmarks.md) now runs on either OS and optionally compares Fastfetch with equivalent core fields.
- Kept the [Windows EXE](https://github.com/zackmsa777-a11y/asmfetch/releases/download/v1.2.0/asmfetch.exe) and [PowerShell bundle](https://github.com/zackmsa777-a11y/asmfetch/releases/download/v1.2.0/asmfetch-win64.zip) available in the same [release](https://github.com/zackmsa777-a11y/asmfetch/releases/tag/v1.2.0).

## 1.1.0

The first public release includes the portable Windows x64 executable and an optional PowerShell module.

- Load the assembly engine once with `Import-Module .\AsmFetch.dll` and run `asmfetch` again in the same shell.
- Query live RAM, disk space, battery and uptime on each full report. Use `-Refresh` to reread hardware identity.
- Use `--fast` for a shorter report or `--plain` for scripts. Both interfaces support styled layouts that adapt to terminal width.
- Measure full command time, process startup and internal rendering with the included [benchmark tools](docs/benchmarks.md).

### Downloads

- [Standalone executable](https://github.com/zackmsa777-a11y/asmfetch/releases/download/v1.1.0/asmfetch.exe)
- [Complete bundle](https://github.com/zackmsa777-a11y/asmfetch/releases/download/v1.1.0/asmfetch-win64.zip)
- [SHA-256 checksums](https://github.com/zackmsa777-a11y/asmfetch/releases/download/v1.1.0/SHA256SUMS.txt)
