@echo off
setlocal
title Cyclex - Install latest build into Cinema 4D 2027
powershell.exe -NoLogo -NoProfile -ExecutionPolicy Bypass -File "%~dp0tools\manual_build.ps1" -InstallLatest
set "cinecycles_exit=%errorlevel%"
echo.
echo Exit code: %cinecycles_exit%
pause
exit /b %cinecycles_exit%
