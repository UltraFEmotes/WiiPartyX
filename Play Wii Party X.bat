@echo off
setlocal
cd /d "%~dp0"
python -u "%~dp0tools\play_debug.py" %*
if errorlevel 1 (
    echo.
    echo Could not start Wii Party X. See the error above.
    pause
    exit /b 1
)
