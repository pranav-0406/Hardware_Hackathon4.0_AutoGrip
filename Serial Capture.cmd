@echo off
setlocal
cd /d "%~dp0"
set /p "psPort=USB serial port (e.g. COM7) "
set /p "psLabel=Class (terminal_block, solder_spool, empty) "
set /p "psSplit=Set (trial, train or test) "
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0tools\Capture.ps1" -Port "%psPort%" -Label "%psLabel%" -Split "%psSplit%"
pause
