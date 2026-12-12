@echo off
setlocal
set "XEDK_ROOT=%~1"
if "%XEDK_ROOT%"=="" set "XEDK_ROOT=%XEDK%"
if "%XEDK_ROOT%"=="" (
  echo ERROR: XEDK is not set.
  exit /b 1
)
set "FXC=%XEDK_ROOT%\bin\win32\fxc.exe"
if not exist "%FXC%" (
  echo ERROR: Cannot find "%FXC%".
  exit /b 1
)
set "VSBIN=%TEMP%\vib360_flat_color.vso"
set "PSBIN=%TEMP%\vib360_flat_color.pso"
"%FXC%" /nologo /T vs_3_0 /E main /Fo "%VSBIN%" "%~dp0src\flat_color.vsh"
if errorlevel 1 exit /b 1
"%FXC%" /nologo /T ps_3_0 /E main /Fo "%PSBIN%" "%~dp0src\flat_color.psh"
if errorlevel 1 exit /b 1
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0tools\embed-shaders.ps1" -VertexInput "%VSBIN%" -PixelInput "%PSBIN%" -Output "%~dp0src\shaders_generated.h"
if errorlevel 1 exit /b 1
if not exist "%~dp0src\shaders_generated.h" exit /b 1
exit /b 0
