@echo off
setlocal
cd /d "%~dp0"

set "STARDUST_PYTHON="
for /f "delims=" %%I in ('py.exe -3 -c "import sys; print(sys.executable) if sys.version_info >= (3, 10) else sys.exit(1)" 2^>nul') do set "STARDUST_PYTHON=%%I"
if not defined STARDUST_PYTHON (
  for /f "delims=" %%I in ('python.exe -c "import sys; print(sys.executable) if sys.version_info >= (3, 10) else sys.exit(1)" 2^>nul') do set "STARDUST_PYTHON=%%I"
)
if not defined STARDUST_PYTHON (
  echo Python 3.10 or newer was not found on PATH.
  echo Install Python and try again.
  pause
  exit /b 2
)
for %%I in ("%STARDUST_PYTHON%") do set "PATH=%%~dpI;%PATH%"

where pwsh.exe >nul 2>nul || (
  echo PowerShell 7 is required to build the PC version.
  echo Install PowerShell 7 and try again.
  pause
  exit /b 2
)

"%STARDUST_PYTHON%" "tools\build_game.py" %*
set "RESULT=%ERRORLEVEL%"
if not "%RESULT%"=="0" echo.
if not "%RESULT%"=="0" echo The build did not complete. Review the message above.
pause
exit /b %RESULT%
