# Run in a fresh x64 PowerShell session. Optional -Baseline takes a previous EXE path.
param(
    [ValidateRange(10, 10000)][int] $Samples = 100,
    [string] $Baseline,
    [string] $Csv
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$exe = Join-Path $root 'asmfetch.exe'
$module = Join-Path $root 'AsmFetch.dll'
$freq = [Diagnostics.Stopwatch]::Frequency
$warm = 10
if ($Baseline) { $Baseline = (Resolve-Path -LiteralPath $Baseline).Path }
if ($Csv -and (Test-Path -LiteralPath $Csv)) { throw 'Use a new CSV filename.' }
if ($Samples % 2) { throw 'Use an even sample count for balanced ordering.' }
$start = [Diagnostics.Stopwatch]::GetTimestamp()
Import-Module $module
$loaded = [Diagnostics.Stopwatch]::GetTimestamp()
$first = asmfetch -Plain
$complete = [Diagnostics.Stopwatch]::GetTimestamp()
if ($first -notmatch 'Memory') { throw 'No full report' }
"PowerShell $($PSVersionTable.PSVersion), $Samples measurements per command after $warm warmups"
'Module import {0:N3} ms, first full command {1:N3} ms' -f (($loaded-$start)*1000/$freq), (($complete-$loaded)*1000/$freq)
$modes = @('exe_full','shell_full','shell_refresh','exe_fast','shell_fast','direct_full','direct_fast')
if ($Baseline) { $modes += 'old_full' }
$timings = @{}
foreach ($mode in $modes) { $timings[$mode] = [double[]]::new($Samples) }
$forward = @($modes)
$reverse = @($modes)
[array]::Reverse($reverse)
for ($i=-$warm; $i -lt $Samples; $i++) {
    if ($i % 2) { $order = $reverse } else { $order = $forward }
    foreach ($mode in $order) {
        # Start after argument selection. Capture the actual report from each call.
        switch ($mode) {
            'old_full' {
                $t = [Diagnostics.Stopwatch]::GetTimestamp()
                $result = & $Baseline --plain
                $elapsed = [Diagnostics.Stopwatch]::GetTimestamp() - $t
            }
            'exe_full' {
                $t = [Diagnostics.Stopwatch]::GetTimestamp()
                $result = & $exe --plain
                $elapsed = [Diagnostics.Stopwatch]::GetTimestamp() - $t
            }
            'exe_fast' {
                $t = [Diagnostics.Stopwatch]::GetTimestamp()
                $result = & $exe --fast --plain
                $elapsed = [Diagnostics.Stopwatch]::GetTimestamp() - $t
            }
            'shell_full' {
                $t = [Diagnostics.Stopwatch]::GetTimestamp()
                $result = asmfetch -Plain
                $elapsed = [Diagnostics.Stopwatch]::GetTimestamp() - $t
            }
            'shell_fast' {
                $t = [Diagnostics.Stopwatch]::GetTimestamp()
                $result = asmfetch -Fast -Plain
                $elapsed = [Diagnostics.Stopwatch]::GetTimestamp() - $t
            }
            'shell_refresh' {
                $t = [Diagnostics.Stopwatch]::GetTimestamp()
                $result = asmfetch -Refresh -Plain
                $elapsed = [Diagnostics.Stopwatch]::GetTimestamp() - $t
            }
            'direct_full' {
                $t = [Diagnostics.Stopwatch]::GetTimestamp()
                $result = [AsmFetch.Report]::Full()
                $elapsed = [Diagnostics.Stopwatch]::GetTimestamp() - $t
            }
            'direct_fast' {
                $t = [Diagnostics.Stopwatch]::GetTimestamp()
                $result = [AsmFetch.Report]::Fast()
                $elapsed = [Diagnostics.Stopwatch]::GetTimestamp() - $t
            }
        }
        if (($result -join ' ') -notmatch 'Memory +[0-9]+%') { throw "Incomplete report from $mode" }
        if ($i -ge 0) { $timings[$mode][$i] = $elapsed * 1000000.0 / $freq }
    }
}
if ($Csv) {
    $rows = for ($i = 0; $i -lt $Samples; $i++) {
        $row = [ordered]@{sample = $i + 1}
        foreach ($name in $modes) { $row[$name+'_us'] = $timings[$name][$i] }
        [pscustomobject]$row
    }
    $csvOptions = @{}
    if ($PSVersionTable.PSVersion.Major -lt 6) { $csvOptions.NoTypeInformation = $true }
    $rows | Export-Csv -LiteralPath $Csv -NoClobber -Encoding UTF8 @csvOptions
}
'Elapsed per report in microseconds, PowerShell output capture included'
foreach ($name in $modes) {
    $series = $timings[$name]
    [array]::Sort($series)
    $mid = $Samples/2
    $median = ($series[$mid-1] + $series[$mid])/2
    $p95 = $series[[math]::Ceiling($Samples*0.95)-1]
    '{0,-16} median {1,10:F2}   p95 {2,10:F2}' -f $name,$median,$p95
}
