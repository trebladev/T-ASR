@echo off
setlocal
cd /d "%~dp0.."
if not defined TASR_MODEL set "TASR_MODEL=%USERPROFILE%\.cache\modelscope\hub\models\Qwen\Qwen3-ASR-1___7B"
if not defined CUDA_PATH exit /b 1
if not exist out mkdir out
set "cupti=%CUDA_PATH%\extras\CUPTI"
set "PATH=%CD%\vendor\libs;%cupti%\lib64;%CUDA_PATH%\bin\x64;%CUDA_PATH%\bin;%PATH%"
cl /nologo /std:c++17 /O2 /MD /EHsc /utf-8 /Iinclude /Isrc /Ivendor\include /I"%cupti%\include" /I"%CUDA_PATH%\include" tests\cuda_graph.cpp src\asr\engine.cpp /Foout\ /Feout\cuda_graph.exe /link vendor\libs\audiocpp.lib "%cupti%\lib64\cupti.lib" "%CUDA_PATH%\lib\x64\cudart.lib"
if errorlevel 1 exit /b 1
out\cuda_graph.exe "%TASR_MODEL%" test.pcm %*
