$ErrorActionPreference = 'Stop'
Set-Location "$PSScriptRoot/.."
$archive = "vendor/llama-b12977.zip"
New-Item -ItemType Directory -Force vendor/llama | Out-Null
curl.exe -fLsS --retry 3 https://github.com/ggml-org/llama.cpp/releases/download/b12977/llama-b12977-bin-win-cuda-13.5-x64.zip -o $archive
if ($LASTEXITCODE -or (Get-FileHash $archive).Hash -ne '9498ee96fc0f1864422d0d9cc82edb0d5e604e3dc1b4dc80560d356a5d623a6e') { throw 'Invalid llama.cpp archive' }
tar.exe -xf $archive -C vendor/llama
if ($LASTEXITCODE -or !(Test-Path vendor/llama/llama-server.exe)) { throw 'Missing llama-server.exe' }
