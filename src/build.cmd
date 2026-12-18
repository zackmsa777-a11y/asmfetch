@echo off
setlocal EnableExtensions
rem Build both versions, or pass "exe" to build only the standalone program.
if /i "%VSCMD_ARG_TGT_ARCH%"=="x64" goto ready
set "vswhere=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%vswhere%" goto missing
for /f "usebackq tokens=*" %%I in (`"%vswhere%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "vsroot=%%I"
if not defined vsroot goto missing
call "%vsroot%\Common7\Tools\VsDevCmd.bat" -no_logo -arch=x64 -host_arch=x64
if errorlevel 1 exit /b 1
:ready
pushd "%~dp0" || exit /b 1
if not defined ASMFETCH_OBJDIR set "ASMFETCH_OBJDIR=%TEMP%\asmfetch-build"
if not exist "%ASMFETCH_OBJDIR%" mkdir "%ASMFETCH_OBJDIR%"
set "ldflags=/nologo /WX /machine:x64 /nodefaultlib /dynamicbase /highentropyva /nxcompat /opt:ref /opt:icf /incremental:no /Brepro /merge:.pdata=.rdata"
set "libs=kernel32.lib ntdll.lib OneCore_apiset.lib"
ml64.exe /nologo /c /W3 /WX /Fo"%ASMFETCH_OBJDIR%\asmfetch.obj" asmfetch.asm
if errorlevel 1 goto failed
link.exe %ldflags% /subsystem:console /entry:start /out:"..\asmfetch.exe" "%ASMFETCH_OBJDIR%\asmfetch.obj" %libs%
if errorlevel 1 goto failed
for %%I in ("..\asmfetch.exe") do echo Built %%~fI  [%%~zI bytes]
if /i "%~1"=="exe" goto success
ml64.exe /nologo /c /W3 /WX /DINPROC /Fo"%ASMFETCH_OBJDIR%\core.obj" asmfetch.asm
if errorlevel 1 goto failed
link.exe %ldflags% /dll /entry:DllMain /export:AsmFetchW /out:"..\AsmFetchCore.dll" ^
  /implib:"%ASMFETCH_OBJDIR%\AsmFetchCore.lib" "%ASMFETCH_OBJDIR%\core.obj" %libs%
if errorlevel 1 goto failed
set "psref="
for /d %%I in ("%SystemRoot%\Microsoft.NET\assembly\GAC_MSIL\System.Management.Automation\v4.0_3.0.0.0*") do set "psref=%%I\System.Management.Automation.dll"
if not defined psref goto noPS
"%SystemRoot%\Microsoft.NET\Framework64\v4.0.30319\csc.exe" /nologo /optimize+ /unsafe /target:library ^
  /platform:x64 /out:"..\AsmFetch.dll" /reference:"%psref%" PowerShell.cs
if errorlevel 1 goto failed
for %%I in ("..\AsmFetchCore.dll" "..\AsmFetch.dll") do echo Built %%~fI  [%%~zI bytes]
:success
popd
exit /b 0
:noPS
echo The PowerShell adapter needs Windows PowerShell 5.1 and .NET Framework. 1>&2
:failed
popd
exit /b 1
:missing
echo Install Visual Studio Build Tools with the C++ x64 tools and a Windows 10 or 11 SDK. 1>&2
exit /b 1
