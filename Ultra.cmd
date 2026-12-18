@echo off
setlocal
set "AsmFetchModule=%~dp0AsmFetch.dll"
"%SystemRoot%\System32\WindowsPowerShell\v1.0\powershell.exe" -NoLogo -NoProfile -NoExit -Command "Import-Module $env:AsmFetchModule -ErrorAction Stop; asmfetch -Color; Write-Host 'Run asmfetch again here.  Try asmfetch -Fast or asmfetch -Help.' -ForegroundColor DarkGray"
