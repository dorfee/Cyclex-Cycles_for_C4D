@echo off
rem Full Windows build for NVIDIA RTX 50xx (Blackwell, CUDA sm_120).
rem Package: dist\Cyclex-<date>-win-rtx50-sm_120\
setlocal
title Cyclex - full Windows build for NVIDIA RTX 50xx (sm_120)
powershell.exe -NoLogo -NoProfile -ExecutionPolicy Bypass -File "%~dp0scripts\build.ps1" -Target All -CudaArch sm_120 %*
set "cyclex_exit=%errorlevel%"
echo.
echo Exit code: %cyclex_exit%
pause
exit /b %cyclex_exit%
