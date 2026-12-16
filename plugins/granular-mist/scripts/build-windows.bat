@echo off
rem ---------------------------------------------------------------------------
rem Double-click wrapper for build-windows.ps1.
rem Runs the PowerShell script with the execution policy bypassed for this run
rem only, then keeps the window open so the result can be read.
rem Extra arguments are passed through, e.g. from a command prompt:
rem     build-windows.bat -Pluginval -Install
rem ---------------------------------------------------------------------------
setlocal

set "SCRIPT=%~dp0build-windows.ps1"

if not exist "%SCRIPT%" (
    echo ERROR: could not find "%SCRIPT%"
    pause
    exit /b 1
)

powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%SCRIPT%" %*
set "RESULT=%ERRORLEVEL%"

echo.
if "%RESULT%"=="0" (
    echo Granular Mist build finished successfully.
) else (
    echo Granular Mist build FAILED with exit code %RESULT%. See the messages above.
)

pause
exit /b %RESULT%
