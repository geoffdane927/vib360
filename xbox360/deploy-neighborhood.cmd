@echo off
setlocal
if "%~1"=="" (
  echo ERROR: no XEX path was supplied.
  exit /b 2
)
if "%~2"=="" (
  echo ERROR: no destination path was supplied.
  exit /b 2
)
if "%XEDK%"=="" (
  echo ERROR: XEDK is not set. Install the full Microsoft Xbox 360 XDK.
  exit /b 3
)
set "XBCP=%XEDK%\bin\win32\xbcp.exe"
if not exist "%XBCP%" (
  echo ERROR: xbcp.exe was not found at "%XBCP%".
  exit /b 4
)
if not exist "%~1" (
  echo ERROR: build output "%~1" does not exist.
  exit /b 5
)
echo Deploying "%~1" to "%~2" through Xbox 360 Neighborhood...
if not "%~3"=="" (
  "%XBCP%" /Y /X:%~3 "%~1" "%~2"
) else (
  "%XBCP%" /Y "%~1" "%~2"
)
if errorlevel 1 (
  echo ERROR: xbcp failed. Check the default console in Neighborhood and verify XBDM is running.
  exit /b 6
)
echo Deployment completed. Launch VibRibbon360.xex from Neighborhood or your dashboard.
exit /b 0
