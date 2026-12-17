@echo off
setlocal
set "helper=%~dp0tools\bed_mode.py"
if not exist "%helper%" set "helper=%USERPROFILE%\WiiPartyX\tools\bed_mode.py"
if not exist "%helper%" (
    echo Wii Party X Bed Mode was not found.
    pause
    exit /b 1
)
start "" pythonw.exe -B "%helper%"
