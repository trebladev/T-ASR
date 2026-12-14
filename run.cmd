@echo off
setlocal
cd /d "%~dp0"
set "PATH=%CD%\vendor\libs;%CUDA_PATH%\bin\x64;%CUDA_PATH%\bin;%PATH%"
out\T-ASR.exe %*
if errorlevel 1 (
  if "%~1"=="" pause
  exit /b 1
)
