# Package a clean runtime from an explicit file list. Run after src\build.cmd.
[CmdletBinding()]
param([string]$Destination = (Join-Path (Split-Path -Parent $PSScriptRoot) 'dist'))

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$files = @(
    'asmfetch.exe', 'AsmFetch.dll', 'AsmFetchCore.dll',
    'View.cmd', 'Ultra.cmd', 'LICENSE', 'NOTICE', 'docs\START-HERE.txt'
)
$paths = foreach ($file in $files) {
    (Get-Item -LiteralPath (Join-Path $root $file)).FullName
}
$destinationPath = (New-Item -ItemType Directory -Path $Destination -Force).FullName
$archive = Join-Path $destinationPath 'asmfetch-win64.zip'
$portable = Join-Path $destinationPath 'asmfetch.exe'
Copy-Item -LiteralPath (Join-Path $root 'asmfetch.exe') -Destination $portable -Force
Compress-Archive -LiteralPath $paths -DestinationPath $archive -CompressionLevel Optimal -Force

# Confirm that an extracted package has the exact audited payload.
$check = Join-Path ([IO.Path]::GetTempPath()) ('asmfetch-check-' + [guid]::NewGuid())
Expand-Archive -LiteralPath $archive -DestinationPath $check
$entries = @(Get-ChildItem -LiteralPath $check -File -Recurse)
if ($entries.Count -ne $paths.Count) { throw 'Unexpected file count in package.' }
foreach ($path in $paths) {
    $copy = Join-Path $check (Split-Path -Leaf $path)
    if ((Get-FileHash -LiteralPath $path).Hash -ne (Get-FileHash -LiteralPath $copy).Hash) {
        throw "Archive verification failed for $path"
    }
}
# Do not import the checked DLLs in this process. Windows locks loaded modules.
$version = & (Join-Path $check 'asmfetch.exe') --version
if ($LASTEXITCODE -ne 0 -or $version -notmatch '^asmfetch \d+\.\d+\.\d+') {
    throw 'The packaged executable failed its version check.'
}
$hashes = foreach ($file in @($portable, $archive)) {
    $sum = (Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash.ToLowerInvariant()
    "$sum  $(Split-Path -Leaf $file)"
}
$hashes | Set-Content -LiteralPath (Join-Path $destinationPath 'SHA256SUMS.txt') -Encoding ascii
Write-Output $version
Write-Output $hashes
# The directory is fresh, contains only the checked files, and is never removed recursively.
foreach ($entry in $entries) { Remove-Item -LiteralPath $entry.FullName }
[IO.Directory]::Delete($check, $false)
