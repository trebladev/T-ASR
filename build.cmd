@echo off
setlocal
where cmake >nul 2>&1 || set "PATH=%ProgramFiles%\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin;%PATH%"
cd /d "%~dp0"
set "dir=build\windows"
set "target=tasr"
set "app=ON"
if /i "%~1"=="ui" set "target=tasr_ui"
if /i "%~1"=="polish" set "target=tasr_polish"
if /i "%~1"=="speech-test" set "target=tasr_speech"
if /i "%~1"=="test" (
  set "dir=build\tests"
  set "target=tasr_tests"
  set "app=OFF"
)
cmake -S . -B "%dir%" -G "Visual Studio 17 2022" -A x64 -DTASR_BUILD_APP=%app% -DBUILD_TESTING=ON
if errorlevel 1 exit /b 1
cmake --build "%dir%" --config Release --target %target% --parallel
if errorlevel 1 exit /b 1
if /i "%~1"=="test" ctest --test-dir "%dir%" -C Release --output-on-failure
if /i "%~1"=="speech-test" pwsh -NoProfile -File tests\speech.ps1
exit /b %errorlevel%
