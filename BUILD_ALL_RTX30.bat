@echo off
rem Full Windows build for NVIDIA RTX 30xx (Ampere, CUDA sm_86).
rem Package: dist\Cyclex-<date>-win-rtx30-sm_86\
setlocal
title Cyclex - full Windows build for NVIDIA RTX 30xx (sm_86)
powershell.exe -NoLogo -NoProfile -ExecutionPolicy Bypass -File "%~dp0scripts\build.ps1" -Target All -CudaArch sm_86 %*
set "cyclex_exit=%errorlevel%"
echo.
echo Exit code: %cyclex_exit%
pause
exit /b %cyclex_exit%
