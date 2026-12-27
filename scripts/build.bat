@echo off
setlocal
if %~1==" (
  echo Usage: build.bat [-ToolchainBin path] [-OutDir path] [-SourceDir path]
)
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0build.ps1" %*
set RC=%ERRORLEVEL%
if not %RC%==0 (
  echo.
  echo Build failed, exit code %RC%.
  pause
  exit /b %RC%
)
echo.
pause
exit /b 0
