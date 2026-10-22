@echo off
setlocal
rem Headless CI entry point. Arguments and exit status pass through unchanged.
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0run_tests.ps1" %*
exit /b %errorlevel%
