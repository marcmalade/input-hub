param(
    [ValidateSet('Debug', 'Release')][string]$Configuration = 'Debug',
    [string]$QtRoot = '',
    [switch]$SmokeTest
)
$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path -Parent $PSScriptRoot
if (-not $QtRoot) { $QtRoot = Join-Path $projectRoot '.deps\Qt\6.8.3\msvc2022_64' }
$executable = Join-Path $projectRoot "build\$Configuration\inputhub.exe"
if (-not (Test-Path -LiteralPath $executable)) { throw "Build the diagnostic first: $executable" }
if (-not (Test-Path -LiteralPath (Join-Path $QtRoot 'bin\Qt6Core.dll'))) { throw "Qt SDK not found: $QtRoot" }
$savedPath = $env:PATH
try {
    $env:PATH = "$(Join-Path $QtRoot 'bin');$savedPath"
    if ($SmokeTest) { & $executable --smoke-test --demo } else { & $executable }
    if ($LASTEXITCODE -ne 0) { throw "Diagnostic exited with code $LASTEXITCODE" }
} finally { $env:PATH = $savedPath }
