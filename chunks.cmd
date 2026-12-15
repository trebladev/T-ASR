@echo off
setlocal
cd /d "%~dp0"
if not defined TASR_PREVIEW_BUCKETS set "TASR_PREVIEW_BUCKETS=2"
call run.cmd %*
exit /b %errorlevel%
