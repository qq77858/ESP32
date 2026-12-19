@echo off
setlocal
cd /d "%~dp0"
if not exist esptool.exe powershell.exe -NoProfile -ExecutionPolicy Bypass -File download-esptool.ps1
if not exist esptool.exe (echo esptool installation failed & pause & exit /b 1)
echo Close serial monitors. Hold BOOT, tap RESET, release BOOT.
set /p "PORT=Bootloader COM port (e.g. COM5): "
if "%PORT%"=="" exit /b 1
choice /c YN /m "Replace firmware with v1.1.2 factory image?"
if errorlevel 2 exit /b 1
esptool.exe --chip esp32s3 --port "%PORT%" --baud 115200 --before default_reset --after hard_reset write_flash 0x0 "..\releases\v1.1.2\LD2410C-v1.1.2-factory.bin"
if errorlevel 1 (echo Flash failed. Check port and download mode.) else (echo Flash successful. Press RESET.)
pause
