# Build and flash script for ESP32-S3 HUB75E FFT Spectrum
# Adjust COM port below as needed.

$ErrorActionPreference = "Stop"

$comPort = "COM8"
$idfExport = "D:\softwares\esp\v5.4.4\.espressif\v5.4.4\esp-idf\export.ps1"

Write-Host "Activating ESP-IDF environment..."
& $idfExport

Write-Host "Setting target to esp32s3..."
idf.py set-target esp32s3

Write-Host "Building..."
idf.py build

Write-Host "Flashing to $comPort..."
idf.py -p $comPort flash monitor
