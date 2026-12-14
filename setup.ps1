# Run once with PowerShell 7. Recognition itself is offline.
$ErrorActionPreference='Stop'
Set-Location $PSScriptRoot
$version='v0.9.8-mr3-acemusic'
function Get-VerifiedFile($Url,$Path,$Hash) {
    if (!(Test-Path $Path)) {
        curl.exe -fsSL --retry 3 $Url -o "$Path.part"
        if ($LASTEXITCODE) { throw "Download failed: $Path" }
        Move-Item -LiteralPath "$Path.part" -Destination $Path
    }
    if ((Get-FileHash $Path).Hash -ne $Hash) { throw "Checksum mismatch: $Path" }
}
New-Item -ItemType Directory -Force vendor/tools | Out-Null
$base="https://github.com/0xShug0/audio.cpp/releases/download/$version/audio-$version"
Get-VerifiedFile "$base-lib-windows-x64-cuda13.3.zip" audio-lib.zip f7a593c8aa47cd5d8d3953f6c4fbbb15bdf83f870f635baba2e88a4d72d150d3
Get-VerifiedFile "$base-bin-windows-x64-cpu.zip" vendor/tools.zip 870a47a2aab40366185d53fa5b1863f956902b80aa8b25c3de1006a75fdd8888
tar.exe -xf audio-lib.zip -C vendor
if ($LASTEXITCODE) { throw 'Library extraction failed' }
tar.exe -xf vendor/tools.zip -C vendor/tools
if ($LASTEXITCODE) { throw 'Tool extraction failed' }
$spec='vendor/audio.cpp/model_specs/qwen3_asr.json'
if (!(Test-Path $spec) -or (Get-FileHash $spec).Hash -ne '3F621A6CE6FD38A0302044B900A874C6EB110F8D6C6BCDC4860FC12BC14CFBBE') {
    $spec='vendor/qwen3_asr.json'
    Get-VerifiedFile 'https://raw.githubusercontent.com/0xShug0/audio.cpp/6358c446c388c4c91e2668c334b27a6fb57fc921/model_specs/qwen3_asr.json' $spec 4e626a7d00bc74dc1f0b69553fbc0742f5cc45629f4f665c466b1021a8573cee
}
(Get-Content $spec -Raw).Replace('model:model.safetensors','model:model.safetensors.index.json') | Set-Content vendor/shards.json -Encoding utf8
./build.cmd
if ($LASTEXITCODE) { throw 'Build failed' }
