@echo off
setlocal
cd /d "%~dp0"
python -u "%~dp0wpx_debug.py" %*
if errorlevel 1 (
    echo.
    echo To install the debug packages, run python -m pip install -r "%~dp0requirements.txt"
    pause
    exit /b 1
)
