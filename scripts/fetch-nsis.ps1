param([string]$Python='python')
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$archive=Join-Path $root '.deps/nsis-3.12.zip'
$expected='56581f90db321581c5381193d796fffcf2d24b2f8fed2160a6c6a3baa67f2c4f'
if(-not (Test-Path -LiteralPath $archive)) {
    New-Item -ItemType Directory -Force (Split-Path $archive) | Out-Null
    & $Python -c 'import pathlib,sys,urllib.request; pathlib.Path(sys.argv[2]).write_bytes(urllib.request.urlopen(sys.argv[1],timeout=90).read())' 'https://downloads.sourceforge.net/project/nsis/NSIS%203/3.12/nsis-3.12.zip' $archive
    if($LASTEXITCODE -ne 0){throw 'NSIS download failed'}
}
if((Get-FileHash -LiteralPath $archive -Algorithm SHA256).Hash.ToLowerInvariant() -ne $expected){throw 'NSIS archive checksum mismatch'}
if(-not (Test-Path -LiteralPath (Join-Path $root '.deps/nsis-3.12/makensis.exe'))){Expand-Archive -LiteralPath $archive -DestinationPath (Join-Path $root '.deps')}
Write-Output 'NSIS 3.12 ready (development-only dependency)'
