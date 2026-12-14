@echo off
setlocal
cd /d "%~dp0"
set "PATH=%CD%\vendor\libs;%CUDA_PATH%\bin\x64;%CUDA_PATH%\bin;%PATH%"
set "app=T-ASR.exe"
if exist out\T-ASR-ui.exe (
  pushd out
  for /f "delims=" %%F in ('dir /b /a-d /od T-ASR*.exe') do (
    if /i "%%F"=="T-ASR.exe" set "app=T-ASR.exe"
    if /i "%%F"=="T-ASR-ui.exe" set "app=T-ASR-ui.exe"
  )
  popd
)
out\%app% %*
if errorlevel 1 (
  if "%~1"=="" pause
  exit /b 1
)
