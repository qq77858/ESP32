# RC4 validation (2026-12-31)

## Native builds, same pinned toolchain and FQBN

| Item | RC3 generic | RC4 generic | Delta |
|---|---:|---:|---:|
| OTA image bytes | 999680 | 977632 | -22048 (-2.21%) |
| Factory image bytes | 1065216 | 1043168 | -22048 |
| Compiler flash bytes | 999568 | 977520 | -22048 |
| Static global RAM bytes | 46188 | 46188 | 0 |
| Flash rodata | 199860 | 176400 | -23460 |
| Flash text | 702370 | 703782 | +1412 |
| Original OTA slot | 1310720 | 1310720 | 0 |
| OTA slot free | 311040 | 333088 | +22048 |

Compiler optimization already `-Os`, debug level none; no LTO or SDK rebuild, no change to Wi-Fi/NAPT/crypto/OTA features or safety features. RC3 baseline immutable commit `0907b8f6de49bbfb16f9f9008312f20b5455cf88`, no owner-specific provisioning in either comparison. Compiler app+bootloader checksums and appended hashes, original partition binary and boot_app0 exact matches, factory layout, S3 headers and SHA checks all PASS. RC4 app passed actual stream parser, factory and malformed images rejected. Native ELF links `tinfl_decompress`, `esp_rom_crc32_le`, `esp_netif_napt_enable`, `ip_napt_enable_netif`, `esp_wifi_set_max_tx_power`, `esp_wifi_get_max_tx_power`, `Security::changePassword`. Raw 35611-byte canonical page present once in baseline app and zero times in RC4 app; compressed 11852-byte gzip page occurs exactly once in RC4 app, and decompression is byte-identical to canonical page. The independent QA verified 10 unchanged non-UI files and all non-root management route bytes unchanged, actual gzip-decoded VM UI and root negotiation/auth/CSP/CSRF/OTA regression, as well as 36 negotiation cases. Existing security, NVS mock, power, subnet and image-gate tests PASS.

## Limits

Identity fallback uses ROM inflate and CRC verification, 35611 + 10992 = 46603 temporary heap bytes (decoder freed before response, HTML freed after response); under insufficient memory it returns retryable HTTP 503, never a truncated 200 or reboot intentionally. Normal gzip path needs no page-sized heap buffer. Repeated physical Accept-Encoding fields are parsed as last value by stock Arduino WebServer; ordinary single combined field is tested. Actual low-heap behavior, physical RF/NAPT, original-firmware and subsequent OTA boot, authenticated on-device browser rendering and real NVS persistence remain NOT_RUN. No physical device touched. No GitHub Actions, Work, Codex or user desktop used. RC4 is generic upgrade, preserves previously stored administrator credential; does not initialize a new owner-specific password on an unprovisioned device.
