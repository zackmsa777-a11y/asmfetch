# Release history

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
