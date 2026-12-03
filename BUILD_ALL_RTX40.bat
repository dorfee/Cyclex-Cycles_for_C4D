@echo off
rem Full Windows build for NVIDIA RTX 40xx (Ada, CUDA sm_89).
rem Package: dist\Cyclex-<date>-win-rtx40-sm_89\
setlocal
title Cyclex - full Windows build for NVIDIA RTX 40xx (sm_89)
powershell.exe -NoLogo -NoProfile -ExecutionPolicy Bypass -File "%~dp0scripts\build.ps1" -Target All -CudaArch sm_89 %*
set "cyclex_exit=%errorlevel%"
echo.
echo Exit code: %cyclex_exit%
pause
exit /b %cyclex_exit%
