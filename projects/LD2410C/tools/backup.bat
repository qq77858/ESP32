@echo off
setlocal
cd /d "%~dp0"
if not exist esptool.exe powershell.exe -NoProfile -ExecutionPolicy Bypass -File download-esptool.ps1
if not exist esptool.exe (echo esptool installation failed & pause & exit /b 1)
echo Close serial monitors and enter download mode.
set /p "PORT=Bootloader COM port (e.g. COM5): "
if "%PORT%"=="" exit /b 1
if exist original-flash.bin (echo Backup exists. Move it first. & pause & exit /b 1)
esptool.exe --chip esp32s3 --port "%PORT%" --baud 115200 read_flash 0 ALL original-flash.bin
if errorlevel 1 (echo Backup failed; do not rely on partial file.) else (echo Backup saved.)
pause
