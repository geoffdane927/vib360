@echo off
setlocal
if "%~1"=="" (
  echo Usage: build-xbdm-queue-lib.cmd ^<project-dir^> ^<intermediate-dir^>
  exit /b 2
)
if "%~2"=="" exit /b 2
set "PROJECT_DIR=%~1"
set "INT_DIR=%~2"
if not exist "%INT_DIR%" mkdir "%INT_DIR%"
where lib.exe >nul 2>nul
if errorlevel 1 (
  echo ERROR: lib.exe was not found. Build from the Visual Studio 2010 Xbox 360 command environment.
  exit /b 3
)
lib.exe /nologo /def:"%PROJECT_DIR%xbdm_queue.def" /machine:POWERPC /out:"%INT_DIR%xbdm_queue.lib"
if errorlevel 1 exit /b %errorlevel%
exit /b 0
