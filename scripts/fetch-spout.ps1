param([string]$Python = 'python')
$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path -Parent $PSScriptRoot
$archive = Join-Path $projectRoot '.deps/spout-sdk-2.007.017.zip'
$destination = Join-Path $projectRoot '.deps/spout-sdk-2.007.017'
$expected = '695f20e3505fa0da51b2eb959af359f5d9e2c914bb9676e9118d19f6a5424bf4'
$uri = 'https://github.com/leadedge/Spout2/releases/download/2.007.017/Spout-SDK-binaries_2-007-017_1.zip'
New-Item -ItemType Directory -Force (Split-Path $archive) | Out-Null
if (-not (Test-Path $archive)) {
    & $Python -c 'import pathlib,sys,urllib.request; pathlib.Path(sys.argv[2]).write_bytes(urllib.request.urlopen(sys.argv[1],timeout=90).read())' $uri $archive
    if ($LASTEXITCODE -ne 0) { throw 'Spout SDK download failed' }
}
$actual = (Get-FileHash -Algorithm SHA256 -LiteralPath $archive).Hash.ToLowerInvariant()
if ($actual -ne $expected) { throw "Spout SDK SHA-256 mismatch: $actual" }
if (-not (Test-Path (Join-Path $destination 'Spout-SDK-binaries/Libs_2-007-017/MD/bin/SpoutDX.dll'))) {
    Expand-Archive -LiteralPath $archive -DestinationPath $destination -Force
}
Write-Host "Spout 2.007.017 ready: $destination"
