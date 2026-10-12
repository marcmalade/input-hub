param(
    [string]$BuildDirectory='build-release',
    [string]$QtRoot='',
    [string]$NsisRoot='',
    [switch]$IncludeLeap
)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
if(-not $QtRoot){$QtRoot=Join-Path $root '.deps/Qt/6.8.3/msvc2022_64'}
if(-not $NsisRoot){$NsisRoot=Join-Path $root '.deps/nsis-3.12'}
$build=[IO.Path]::GetFullPath((Join-Path $root $BuildDirectory))
$artifacts=Join-Path $root 'artifacts'
$variant=if($IncludeLeap){'-with-Orion'}else{''}
$stage=Join-Path $artifacts ('INPUT-HUB-1.0.0-win64'+$variant+'-'+(Get-Date -Format 'yyyyMMdd-HHmmss'))
New-Item -ItemType Directory -Force $stage | Out-Null
$exe=Join-Path $build 'Release/inputhub.exe'
if(-not (Test-Path -LiteralPath $exe)){throw "Release executable missing: $exe"}
Copy-Item -LiteralPath $exe -Destination $stage
foreach($dll in @('SpoutDX.dll','Spout.dll','onnxruntime.dll')) {
    $source=Join-Path $build "Release/$dll"
    if(Test-Path -LiteralPath $source){Copy-Item -LiteralPath $source -Destination $stage}
}
if($IncludeLeap){foreach($dll in @('LeapC.dll','Leap.dll')){
    $source=Join-Path $build "Release/$dll"
    if(Test-Path -LiteralPath $source){Copy-Item -LiteralPath $source -Destination $stage}
}}
$savedPath=$env:PATH
try {
    $env:PATH="$(Join-Path $QtRoot 'bin');$savedPath"
    & (Join-Path $QtRoot 'bin/windeployqt.exe') --verbose 0 --release --no-translations --no-compiler-runtime --plugindir (Join-Path $stage 'plugins') --qml-deploy-dir (Join-Path $stage 'qml') --qmldir (Join-Path $root 'qml') (Join-Path $stage 'inputhub.exe')
    if($LASTEXITCODE -ne 0){throw 'windeployqt failed'}
} finally {$env:PATH=$savedPath}
# windeployqt deploys the native platform only. Headless explicitly uses offscreen.
Copy-Item -LiteralPath (Join-Path $QtRoot 'plugins/platforms/qoffscreen.dll') -Destination (Join-Path $stage 'plugins/platforms')
# Ship the release CRT app-locally; users do not need an elevated redist install.
$cache=Get-Content -LiteralPath (Join-Path $build 'CMakeCache.txt')
$instance=($cache | Where-Object {$_ -like 'CMAKE_GENERATOR_INSTANCE:INTERNAL=*'}) -replace '^.*?=',''
$crt=Get-ChildItem -LiteralPath (Join-Path $instance 'VC/Redist/MSVC') -Directory |
    Where-Object {$_.Name -match '^\d'} | Sort-Object Name -Descending | Select-Object -First 1
$crtDir=Get-ChildItem -LiteralPath (Join-Path $crt.FullName 'x64') -Directory | Where-Object {$_.Name -like 'Microsoft.VC*.CRT'} | Select-Object -First 1
if(-not $crtDir){throw 'Visual C++ release CRT directory unavailable'}
Get-ChildItem -LiteralPath $crtDir.FullName -Filter '*.dll' | Copy-Item -Destination $stage
New-Item -ItemType Directory -Force (Join-Path $stage 'models/face'),(Join-Path $stage 'examples'),(Join-Path $stage 'docs') | Out-Null
foreach($name in @('lm_model0_opt.onnx','mnv3_detection_opt.onnx')){
    $model=Join-Path $root ".deps/face/$name"
    if(Test-Path -LiteralPath $model){Copy-Item -LiteralPath $model -Destination (Join-Path $stage 'models/face')}
}
Copy-Item -LiteralPath (Join-Path $root 'docs/phase5-demo.ihub') -Destination (Join-Path $stage 'examples/demo.ihub')
Copy-Item -LiteralPath (Join-Path $root 'docs/phase6-live.ihub') -Destination (Join-Path $stage 'examples/live-q2n.ihub')
foreach($name in @('USER_GUIDE.md','HEADLESS.md','DEVELOPMENT.md','ARCHITECTURE.md','PHASE_5_FORMATS.md','PUBLIC_API.md','ROUTING.md','THIRD_PARTY.md')){
    Copy-Item -LiteralPath (Join-Path $root "docs/$name") -Destination (Join-Path $stage 'docs')
}
Copy-Item -LiteralPath (Join-Path $root 'docs/TUTORIAL.html') -Destination (Join-Path $stage 'docs')
Copy-Item -LiteralPath (Join-Path $root 'docs/help') -Destination (Join-Path $stage 'docs') -Recurse
Copy-Item -LiteralPath (Join-Path $root 'docs/third_party') -Destination (Join-Path $stage 'docs') -Recurse
Copy-Item -LiteralPath (Join-Path $QtRoot 'sbom') -Destination (Join-Path $stage 'docs/third_party/Qt-SBOM') -Recurse
Copy-Item -LiteralPath (Join-Path $root 'assets') -Destination $stage -Recurse
@('[Paths]','Prefix=.','Plugins=plugins','QmlImports=qml') | Set-Content -LiteralPath (Join-Path $stage 'qt.conf') -Encoding ascii
# The generated uninstall list removes only packaged files. User projects are retained.
$uninstall=Join-Path $stage 'uninstall-files.nsh'
$lines=@(Get-ChildItem -LiteralPath $stage -File -Recurse | ForEach-Object {
    $relative=[IO.Path]::GetRelativePath($stage,$_.FullName)
    'Delete "$INSTDIR\'+$relative+'"'
})
$directories=Get-ChildItem -LiteralPath $stage -Directory -Recurse | Sort-Object {$_.FullName.Length} -Descending
$lines+=@($directories | ForEach-Object {'RMDir "$INSTDIR\'+[IO.Path]::GetRelativePath($stage,$_.FullName)+'"'})
$lines | Set-Content -LiteralPath $uninstall -Encoding utf8
$installer=Join-Path $artifacts ("INPUT-HUB-1.0.0-Setup$variant.exe")
& (Join-Path $NsisRoot 'makensis.exe') /V2 "/DSTAGE=$stage" "/DOUTPUT=$installer" (Join-Path $PSScriptRoot 'inputhub-installer.nsi')
if($LASTEXITCODE -ne 0){throw 'NSIS installer compilation failed'}
$manifest=Get-ChildItem -LiteralPath $stage -File -Recurse | ForEach-Object {
    [ordered]@{path=[IO.Path]::GetRelativePath($stage,$_.FullName);sha256=(Get-FileHash -LiteralPath $_.FullName -Algorithm SHA256).Hash;bytes=$_.Length}
}
$manifest | ConvertTo-Json -Depth 4 | Set-Content -LiteralPath (Join-Path $artifacts ("manifest$variant.json")) -Encoding utf8
$symbols=Join-Path $artifacts 'symbols'
New-Item -ItemType Directory -Force $symbols | Out-Null
Get-ChildItem -LiteralPath (Join-Path $build 'Release') -Filter '*.pdb' | Copy-Item -Destination $symbols
Get-FileHash -LiteralPath $installer -Algorithm SHA256 | Format-List
Write-Output "STAGE=$stage"
Write-Output "INSTALLER=$installer"
