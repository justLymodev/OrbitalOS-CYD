@echo off
chcp 65001 >nul
cd /d "%~dp0"
python "%~dp0auto_flash_cyd.py" %*
if errorlevel 1 pause
