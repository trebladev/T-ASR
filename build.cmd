@echo off
setlocal
cd /d "%~dp0"
if not defined VCINSTALLDIR call "%ProgramFiles%\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat"
if errorlevel 1 exit /b 1
if not exist out mkdir out
if /i "%~1"=="test" goto test
set "target=T-ASR"
if /i "%~1"=="ui" set "target=T-ASR-ui"
if /i "%~1"=="speech-test" set "target=T-ASR-speech-test"
cl /nologo /utf-8 /O2 /std:c++17 /EHsc /W4 /DUNICODE /D_UNICODE /DAUDIOCPP_USE_DLL /Ivendor\include main.cpp desktop.cpp /Foout\ /Feout\%target%.exe /link vendor\libs\audiocpp.lib user32.lib shell32.lib winmm.lib gdi32.lib
if errorlevel 1 exit /b 1
if /i "%~1"=="speech-test" pwsh -NoProfile -File tests\speech.ps1
exit /b %errorlevel%

:test
cl /nologo /utf-8 /std:c++17 /EHsc /W4 tests\terms.cpp /Foout\terms.obj /Feout\terms.exe
if errorlevel 1 exit /b 1
out\terms.exe
if not "%errorlevel%"=="0" exit /b 1
echo Vocabulary and number tests passed.
cl /nologo /utf-8 /O2 /std:c++17 /EHsc /W4 tests\incremental.cpp /Foout\incremental.obj /Feout\incremental.exe
if errorlevel 1 exit /b 1
out\incremental.exe
if errorlevel 1 exit /b 1
cl /nologo /utf-8 /O2 /std:c++17 /EHsc /W4 tests\overlay.cpp /Foout\overlay.obj /Feout\overlay.exe
if errorlevel 1 exit /b 1
out\overlay.exe
exit /b %errorlevel%
