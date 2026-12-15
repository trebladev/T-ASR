# Run once with PowerShell 7. Recognition itself is offline.
param([ValidateSet('cuda','vulkan')][string]$Backend = 'cuda')
$Backend = $Backend.ToLowerInvariant()
$ErrorActionPreference='Stop'
Set-Location (Split-Path $PSScriptRoot)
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
if ($Backend -eq 'vulkan') {
    $archive='audio-lib-vulkan.zip'
    Get-VerifiedFile "$base-lib-windows-x64-vulkan.zip" $archive 6862a464e8b79547b1bb77cb91f4bdd95b89ac3cd5c634db7041abc383ebb33c
} else {
    $archive='audio-lib.zip'
    Get-VerifiedFile "$base-lib-windows-x64-cuda13.3.zip" $archive f7a593c8aa47cd5d8d3953f6c4fbbb15bdf83f870f635baba2e88a4d72d150d3
}
Get-VerifiedFile "$base-bin-windows-x64-cpu.zip" vendor/tools.zip 870a47a2aab40366185d53fa5b1863f956902b80aa8b25c3de1006a75fdd8888
tar.exe -xf $archive -C vendor
if ($LASTEXITCODE) { throw 'Library extraction failed' }
Set-Content vendor/backend.txt $Backend -Encoding ascii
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
