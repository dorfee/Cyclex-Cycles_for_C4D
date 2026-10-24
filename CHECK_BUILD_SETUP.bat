@echo off
setlocal
title Cinecycles - Check build paths
powershell.exe -NoLogo -NoProfile -ExecutionPolicy Bypass -File "%~dp0tools\manual_build.ps1" -Target All -CheckOnly
set "cinecycles_exit=%errorlevel%"
echo.
echo Exit code: %cinecycles_exit%
pause
exit /b %cinecycles_exit%
