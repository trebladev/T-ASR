param([string]$ModelDir = "$HOME\.cache\modelscope\hub\models\Qwen\Qwen3-ASR-1___7B")
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path -LiteralPath $ModelDir).Path
if (!(Test-Path -LiteralPath "$root\model.safetensors.index.json")) {
    throw 'Expected a sharded Qwen3-ASR model directory containing model.safetensors.index.json.'
}
New-Item -ItemType Directory -Force "$(Split-Path $PSScriptRoot)\models" | Out-Null
foreach ($type in 'q8_0','f16') {
    $file = "$(Split-Path $PSScriptRoot)\models\$type.gguf"
    if (Test-Path $file) { continue }
    & "$(Split-Path $PSScriptRoot)\vendor\tools\audiocpp_gguf.exe" --input "$root\model.safetensors.index.json" --root $root --family qwen3_asr --output "$file.tmp.gguf" --type $type
    if ($LASTEXITCODE) { throw "Conversion failed: $type" }
    Move-Item -LiteralPath "$file.tmp.gguf" -Destination $file
}
