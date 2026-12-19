#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
# Install arduino-cli and ESP32 Arduino core 2.0.17 first; see docs/build.md.
arduino-cli compile --fqbn 'esp32:esp32:esp32s3:USBMode=hwcdc,CDCOnBoot=cdc,FlashSize=4M,FlashMode=dio,PSRAM=disabled,PartitionScheme=default' --output-dir ./build source/LD2410C_OTA_120
