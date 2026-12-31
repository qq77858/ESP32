# ESP32-S3 WiFi repeater native build preflight

2026-12-31 UTC. Only the Dot Linux x86_64 cloud computer was used; no GitHub Actions, external cloud build worker, user computer, server, hardware flashing, or system-level installation.

## Why the pinned candidate changed
The historical firmware used Arduino-ESP32 2.0.17. The existing ESP32-S3 build lacks lwIP forwarding/NAPT (source audit). The independent candidate is Arduino-ESP32 **3.1.3**. Its real downloaded SDK, idf-release_v5.3-489d7a2b-v1, was installed from official board-index archives after SHA-256 verification. The actual esp32s3/dio_qspi/include/sdkconfig.h contains:

- CONFIG_LWIP_IP_FORWARD 1
- CONFIG_LWIP_IPV4_NAPT 1
- CONFIG_LWIP_IPV4_NAPT_PORTMAP 1

The actual SDK archives export esp_netif_napt_enable, esp_netif_napt_disable, ip_napt_enable, ip_napt_enable_netif, and ip_napt_enable_no. No project-defined fake config macros or linker stubs are used.

## Toolchain and network preflight
- Arduino CLI 1.1.1 (commit fa6eafcb, official checksum verified).
- ESP32 Arduino core 3.1.3 installed using Arduino CLI; official platform and tools archive SHA-256 verified before install.
- Xtensa GCC package esp-x32@2405 (13.2.0_20240530).
- SDK esp32-arduino-libs@idf-release_v5.3-489d7a2b-v1.
- Official core dependency is esptool_py@4.9.dev3; its actual executable reports esptool.py v4.8.1, which is recorded distinctly.
- CLI Go downloader couldn't resolve DNS (network unreachable). Ordinary HTTPS curl downloads from official Arduino/Espressif asset URLs and index-announced release URLs succeeded. Official archives were cached locally and checksum verified; CLI then installed entirely from its normal cache.
- Initial default CLI home/cache path was read-only; configured separate writable data, user, download and build_cache directories. No permissions elevated.
- setup-toolchain.sh and Linux x64 lockfile identify the reproducible official archives. The exact component installation sequence was actually performed; the packaged convenience script itself has only been shell-syntax checked. It fails if the indexed target archives differ from the lock.

## Actual minimal compile and link evidence
ESP32-S3 target: esp32:esp32:esp32s3:USBMode=hwcdc,CDCOnBoot=cdc,FlashSize=4M,FlashMode=dio,PSRAM=disabled,PartitionScheme=default.
A minimal sketch calling WiFi.AP.enableNAPT(true) in AP+STA mode compiled and linked successfully:
- program 863,816 / 1,310,720 bytes (65%);
- global data 43,308 / 327,680 bytes (13%);
- final ELF symbols: APClass::enableNAPT(bool), esp_netif_napt_enable, ip_napt_enable_netif.
This proves compilation/linking with actual NAPT support, **not** real traffic forwarding.

## Static compatibility versus original v1.2.0
The original release OTA and factory images were obtained from the repository at c7e196c2e8e2dc5632661627827eb16d82f796bb and both original SHA-256 values verified against its SHA256SUMS.txt. Compared directly with the compiled NAPT seam reference:
- partition table binary 3072 bytes exactly matches original factory range 0x8000–0x8bff;
- boot_app0 8192 bytes exactly matches original factory range 0xe000–0xffff;
- original and candidate app image headers both ESP32-S3 chip ID 9, DIO mode 0x02, encoded speed/size 0x2f (80 MHz/4 MB), min revision 0, max revision 65535, appended SHA-256 valid.
- Actual seam app 863,920 binary bytes is within original 1.25 MiB OTA slot.
- Candidate bootloader checksum and appended validation hash checked by actual esptool image_info.

Hardware bootloader/runtime interaction, flash integrity under interrupted update, AP/STA forwarding, DNS, and real old-device OTA are still **NOT_RUN**. Do not treat this as approval to flash an irreplaceable device.

## Compatibility caveat from upstream
Espressif's ESP32-S3 v5.3 bootloader guidance says field OTA keeps the old bootloader in place and is intended to support newer app versions. It also notes that backward direction (new bootloader to older app) may not be supported, and requires OTA testing against the exact production bootloader. The static binary comparison above is therefore a necessary check, not a replacement for testing the original installed v1.2.0 bootloader. Keep the original full factory image as a rescue option if the new factory image is installed.

Source: https://docs.espressif.com/projects/esp-idf/en/v5.3/esp32s3/api-guides/bootloader.html

The first whole-program compilation exposed a project-header conflict with Arduino 3.x <Network.h> and an Arduino HEX macro collision. Source owners corrected them. The next attempt found a stale cached object from the removed source filename at link, so final builds use a fresh explicit work directory and --clean, with failure diagnostics retained. No stale cached object is accepted in a release.
