$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot
if ($env:CUDA_PATH) { $env:Path = "$env:CUDA_PATH\bin\x64;$env:CUDA_PATH\bin;$env:Path" }
$env:Path = "$root\vendor\libs;$env:Path"
[Console]::OutputEncoding = [Text.Encoding]::UTF8
$pcm = "$root\out\speech-test.pcm"
$cases = @(
    @{ Say = '这本书一百二十三块钱'; Expect = '这本书123块钱' }
    @{ Say = '验证码是一二三四五六'; Expect = '验证码是123456' }
    @{ Say = '今天下午三点我们一起开会'; Expect = '今天下午三点我们一起开会' }
    @{ Say = '我吃了一块蛋糕'; Expect = '我吃了一块蛋糕' }
)
& "$root\sample.ps1" -Text (($cases.Say -join '。') + '。') -OutputPath $pcm
$lines = & "$root\out\T-ASR-speech-test.exe" --bench $pcm 1
$lines | Where-Object { $_ -match '^Backend: ' } | Write-Host
if ($LASTEXITCODE) { throw "ASR failed ($LASTEXITCODE)" }
$first = $lines | Where-Object { $_ -match '^First .*? ms \| ' }
if (!$first) { throw 'Missing benchmark transcript' }
$actual = $first -replace '^First .*? ms \| ', ''
Write-Host "Transcript: $actual"
$expected = $cases.Expect -join ''
if (($actual -replace '[\s，。！？、,.!?]', '') -cne $expected) {
    throw "Speech regression. Expected (without punctuation or spaces): $expected"
}
Write-Host 'Speech number tests passed.'
