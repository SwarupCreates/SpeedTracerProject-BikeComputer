$ErrorActionPreference = 'Stop'

$repoRoot = Split-Path -Parent $PSScriptRoot
$src = Join-Path $repoRoot 'tests\test_altitude_reference.cpp'
$exe = Join-Path $env:TEMP 'test_altitude_reference.exe'

$gppCmd = Get-Command g++ -ErrorAction SilentlyContinue
if (-not $gppCmd) {
  $winLibsBin = Get-ChildItem -Path "$env:LOCALAPPDATA\Microsoft\WinGet\Packages\BrechtSanders.WinLibs*" -Recurse -Filter "g++.exe" -ErrorAction SilentlyContinue |
                Select-Object -First 1 -ExpandProperty DirectoryName
  if ($winLibsBin) {
    $env:PATH = "$winLibsBin;$env:PATH"
  }
}

$gpp = (Get-Command g++ -ErrorAction Stop).Source
Write-Host "Using g++: $gpp"

& $gpp -std=c++17 -O2 -Wall -Wextra -Werror $src -o $exe
if ($LASTEXITCODE -ne 0) {
  exit $LASTEXITCODE
}

& $exe
exit $LASTEXITCODE
