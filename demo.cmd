@echo off
cd /d "%~dp0"
call run.cmd --demo
if errorlevel 1 pause
