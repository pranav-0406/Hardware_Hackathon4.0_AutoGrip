@echo off
cd /d "%~dp0"
python "%~dp0tools\PrepareImages.py" --open %*
pause
