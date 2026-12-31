# RC2 validation (2026-12-31)

- Verified native cloud toolchain restoration using locked setup script; actual Arduino CLI 1.1.1 and Core 3.1.3 with NAPT support. No GitHub Actions.
- Project host tests, source contract validation (11 files, 9 management routes), provisioning record tests, mocked actual generic and dummy-fixture Security.cpp tests, plus independent host review: PASS.
- One owner-specific private release candidate using generic source plus a separate ignored private header underwent actual ESP32-S3 build and partition, app/bootloader, factory component, checksum, and independent static parser validation: PASS. The original double OTA layout/boot_app0 exactly match. Generic ordinary cold-boot branch was checked with host mocks; no separate generic RC2 native release is asserted here.
- Owner-specific binaries, private build header, private SHA256 manifests, and actual user credentials are intentionally not included in this public repository. Public generic source has no preset password.
- Physical ESP32-S3 boot/NVS power-loss, public/private RC2 actual upgrade, packet forwarding, and real device performance: NOT_RUN.
