@echo off
setlocal
title Cinecycles - Build Cycles worker
powershell.exe -NoLogo -NoProfile -ExecutionPolicy Bypass -File "%~dp0tools\manual_build.ps1" -Target Worker
set "cinecycles_exit=%errorlevel%"
echo.
echo Exit code: %cinecycles_exit%
pause
exit /b %cinecycles_exit%
