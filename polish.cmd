@echo off
setlocal
cd /d "%~dp0"
set "PATH=%CD%\vendor\libs;%CUDA_PATH%\bin\x64;%CUDA_PATH%\bin;%PATH%"
set "TASR_POLISH=1"
if not exist vendor\llama\llama-server.exe (
  pwsh -NoProfile -File scripts\setup_llama.ps1
  if errorlevel 1 exit /b 1
)
if not exist out\T-ASR-polish.exe call build.cmd polish
if not exist out\T-ASR-polish.exe exit /b 1
out\T-ASR-polish.exe
if errorlevel 1 pause
