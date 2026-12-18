$ErrorActionPreference='Stop'
$root = Split-Path -Parent $PSScriptRoot
Import-Module (Join-Path $root 'AsmFetch.dll') -ErrorAction Stop
$version = & (Join-Path $root 'asmfetch.exe') --version
if ((asmfetch --version) -ne $version) { throw 'Version mismatch' }
if ((asmfetch -Help) -notmatch 'Refresh') { throw 'Missing help' }
$full = asmfetch -Refresh -Plain
$fast = asmfetch --fast --plain
if ($full -notmatch 'physical' -or $fast -match 'physical|Battery|Disk |GPU ') { throw 'Views mixed' }
if ($full -notmatch 'Memory' -or $fast -notmatch 'Memory') { throw 'Missing RAM' }
if ((asmfetch --color --no-logo) -notmatch '\x1b\[') { throw 'Missing color' }
if ((asmfetch --color --no-color) -match '\x1b\[') { throw 'Unexpected color' }
if ((Get-AsmFetch -Plain) -notmatch 'physical') { throw 'Full view lost' }
if ((asmfetch -Fast -Bench) -notmatch 'ns/report') { throw 'Missing benchmark' }
if ([AsmFetch.Report]::Fast() -match 'physical') { throw 'Fast API failure' }
if ([AsmFetch.Report]::Full() -notmatch 'Memory') { throw 'Full API failure' }
$rejected = $false
try { $null = asmfetch --invalid } catch { $rejected = $true }
if (-not $rejected) { throw 'Invalid arguments accepted' }
Write-Output "PowerShell $($PSVersionTable.PSVersion) command and API checks passed."
