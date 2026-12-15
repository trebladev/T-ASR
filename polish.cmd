@echo off
setlocal
cd /d "%~dp0"
set "PATH=%CD%\vendor\libs;%CUDA_PATH%\bin\x64;%CUDA_PATH%\bin;%PATH%"
set "OLLAMA_HOST=127.0.0.1:11434"
set "TASR_POLISH=1"
if not exist out\T-ASR-polish.exe call build.cmd polish
if not exist out\T-ASR-polish.exe exit /b 1
ollama show qwen3:4b >nul
if errorlevel 1 (
  echo Local qwen3:4b unavailable. Using ASR only.
  set "TASR_POLISH=0"
)
out\T-ASR-polish.exe
if errorlevel 1 pause
