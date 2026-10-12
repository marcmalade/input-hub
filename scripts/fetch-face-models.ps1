$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path $PSScriptRoot -Parent
$dependencyRoot = Join-Path $projectRoot '.deps'
$modelRoot = Join-Path $dependencyRoot 'face'
New-Item -ItemType Directory -Force $modelRoot | Out-Null
$revision = '50c09741897010faad721a218b2bbe14ecad6251'
$files = @(
    @{Name='lm_model0_opt.onnx'; Hash='43C9C58F03701CC15B8423C49B78AF348A6397334D348887E0FDA59013275C29'},
    @{Name='mnv3_detection_opt.onnx'; Hash='0E8E4806766D85AB067A52C7AF0DCB59EB7F9DFE580B44F20A8E6AB712D89809'}
)
foreach ($file in $files) {
    $destination = Join-Path $modelRoot $file.Name
    Invoke-WebRequest "https://raw.githubusercontent.com/emilianavt/OpenSeeFace/$revision/models/$($file.Name)" -OutFile $destination
    if ((Get-FileHash -LiteralPath $destination -Algorithm SHA256).Hash -ne $file.Hash) { throw "Model checksum mismatch: $($file.Name)" }
}
$archive = Join-Path $dependencyRoot 'ort.zip'
Invoke-WebRequest 'https://github.com/microsoft/onnxruntime/releases/download/v1.22.0/onnxruntime-win-x64-1.22.0.zip' -OutFile $archive
if ((Get-FileHash -LiteralPath $archive -Algorithm SHA256).Hash -ne '174C616EFC0271194488642A72F1A514E01487DA4DFE84C49296D66E40EBE0DA') { throw 'ONNX Runtime checksum mismatch' }
Expand-Archive -LiteralPath $archive -DestinationPath $dependencyRoot -Force
Write-Output 'Optional CPU models downloaded and verified. Reconfigure CMake to enable face inference.'
