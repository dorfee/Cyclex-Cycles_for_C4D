@echo off
setlocal
title Cinecycles - Build plugin and worker
powershell.exe -NoLogo -NoProfile -ExecutionPolicy Bypass -File "%~dp0tools\manual_build.ps1" -Target All
set "cinecycles_exit=%errorlevel%"
echo.
echo Exit code: %cinecycles_exit%
pause
exit /b %cinecycles_exit%
