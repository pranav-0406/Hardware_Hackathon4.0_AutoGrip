@echo off
cd /d "%~dp0"
python -I -c "import PIL" 2>nul || python -m pip install -r tools\requirements.txt
python "%~dp0tools\CaptureWiFi.py"
pause
