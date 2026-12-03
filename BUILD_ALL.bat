@echo off
setlocal
title Cyclex - full build (dependencies, Cycles worker, plugin, package)
powershell.exe -NoLogo -NoProfile -ExecutionPolicy Bypass -File "%~dp0scripts\build.ps1" -Target All %*
set "cyclex_exit=%errorlevel%"
echo.
echo Exit code: %cyclex_exit%
pause
exit /b %cyclex_exit%
