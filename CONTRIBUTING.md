# Contributing

Use [issues](https://github.com/zackmsa777-a11y/asmfetch/issues) for bugs or proposals. A short command and redacted output are especially helpful for differences between Windows versions, shells and console widths.

## Build on Windows x64

Install Visual Studio Build Tools with the C++ x64 toolset and a Windows SDK. The build script finds Visual Studio through `vswhere` and calls `ml64.exe` and `link.exe`. The PowerShell adapter also needs Windows PowerShell 5.1 and the .NET Framework C# compiler.

```powershell
git clone https://github.com/zackmsa777-a11y/asmfetch.git
cd asmfetch
.\src\build.cmd
.\asmfetch.exe --version
```

For the portable EXE alone, run `.\src\build.cmd exe`. Close any shell that has the module loaded before rebuilding its DLLs.

## Test a change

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
- Keep assembly changes compatible with the Windows x64 calling convention. Preserve nonvolatile registers and the documented output buffer bounds.
- For performance work, include [repeatable measurements](docs/benchmarks.md) and specify whether they include startup or terminal drawing.
- Remove user names, machine names and local paths from logs. Build products and benchmark CSVs are ignored by Git.

## Prepare a release

Build and run the tests, then run `.\tools\package.ps1`. It creates the executable, the bundle and `SHA256SUMS.txt` under `dist`. It extracts the bundle and verifies the files before producing checksums. Keep the version in the assembly string, adapter assembly and release notes in sync.

Contributions are distributed under the [Apache License 2.0](LICENSE).
