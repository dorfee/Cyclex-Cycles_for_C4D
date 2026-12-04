@echo off
rem Full Windows build for every NVIDIA GPU from GeForce GTX 10xx on, in one package:
rem CUDA sm_61, sm_75, sm_86, sm_89, sm_120 + compute_75 PTX. Builds several kernels, takes long.
rem Package: dist\Cyclex-<date>-win-nvidia-all\Cyclex\
setlocal
title Cyclex - full Windows build for NVIDIA GTX 10xx and newer (all kernels)
powershell.exe -NoLogo -NoProfile -ExecutionPolicy Bypass -File "%~dp0scripts\build.ps1" -Target All -CudaArch all %*
set "cyclex_exit=%errorlevel%"
echo.
echo Exit code: %cyclex_exit%
pause
exit /b %cyclex_exit%
