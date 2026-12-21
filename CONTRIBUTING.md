# Contributing

Use [issues](https://github.com/zackmsa777-a11y/asmfetch/issues) for bugs or proposals. Include a short command and redacted output along with the OS, architecture, shell and terminal width.

## Build on Linux

Use GNU binutils (`as` and `ld`) and a POSIX shell on a 64-bit x86 or ARM Linux host. The build script selects the target with `uname -m`.

```sh
git clone https://github.com/zackmsa777-a11y/asmfetch.git
cd asmfetch
./linux/build.sh
./linux/asmfetch --version
python3 linux/test.py
python3 linux/test.py --builtin
```

To cross-assemble with a matching GNU toolchain, set both variables, for example `ARCH=aarch64 CROSS_COMPILE=aarch64-linux-gnu- ./linux/build.sh`. Run the tests on the target architecture. CI uses a native runner for each target and checks the ELF program headers, kernel readings, thread affinity, terminal widths, UTF-8 handling and archive contents.

The entry files define the calling conventions and system calls. Keep option handling and layout shared in `linux/main.inc` and `linux/display.inc`. The build assembles the same sources a second time with `BASH_BUILTIN` defined. The adapter in `linux/bash.inc` saves the caller’s registers and returns the status to Bash. Keep collector data PC-relative and reread it on each call. Test both modes whenever you change shared code.

## Build on Windows x64

Install Visual Studio Build Tools with the C++ x64 toolset and a Windows SDK. The build script finds Visual Studio through `vswhere` and calls `ml64.exe` and `link.exe`. The PowerShell adapter also needs Windows PowerShell 5.1 and the .NET Framework C# compiler.

```powershell
git clone https://github.com/zackmsa777-a11y/asmfetch.git
cd asmfetch
.\src\build.cmd
.\asmfetch.exe --version
```

For the portable EXE alone, run `.\src\build.cmd exe`. Close any shell that has the module loaded before rebuilding its DLLs.

## Test on Windows

Python 3 is only required for the test and benchmark tools. They use the standard library.

```powershell
python .\tools\check.py
python .\tools\check-session.py
powershell.exe -NoProfile -File .\tools\check-shell.ps1
pwsh.exe -NoProfile -File .\tools\check-shell.ps1
```

The first suite checks the executable against local Windows readings, flags and redirected text. The second exercises native buffer limits, concurrent requests and handle reuse. Run the shell checks in each installed PowerShell version. CI covers both 5.1 and 7.

## Before opening a pull request

- Include the smallest change and a regression test that demonstrates the behavior.
- Follow the calling convention of the target platform. Preserve nonvolatile registers and the documented output buffer bounds.
- For performance work, include [repeatable measurements](docs/benchmarks.md) and specify whether they include startup or terminal drawing.
- Remove user names, machine names and local paths from logs. Build products and benchmark CSVs are ignored by Git.

## Prepare a release

Keep the versions in `src/asmfetch.asm`, `src/PowerShell.cs`, `linux/main.inc` and the release notes in sync. Build and test all targets from the same commit.

The Linux workflow produces one tested `.tar.gz` per architecture with `asmfetch`, `asmfetch.so`, `LICENSE` and `NOTICE`. On Windows, `.\tools\package.ps1` creates the executable, the verified ZIP bundle and checksums under `dist`. Collect the four downloads and generate a combined `SHA256SUMS.txt` before publishing them together.

Contributions are distributed under the [Apache License 2.0](LICENSE).
