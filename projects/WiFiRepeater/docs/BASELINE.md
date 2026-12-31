# 既有固件及兼容性基线

基线提交：`c7e196c2e8e2dc5632661627827eb16d82f796bb`，原 LD2410C v1.2.0 不改动。

- 官方 Arduino CLI；原 Arduino ESP32 2.0.17，ESP32-S3 Dev Module。
- FQBN: `esp32:esp32:esp32s3:USBMode=hwcdc,CDCOnBoot=cdc,FlashSize=4M,FlashMode=dio,PSRAM=disabled,PartitionScheme=default`，原 Flash frequency 80 MHz。
- OTA 应用镜像上限 0x140000（1,310,720 bytes），factory 完整镜像含 bootloader、partitions、boot_app0 和应用，不可用作 Web OTA。
- 原分区偏移：nvs 0x9000/0x5000，otadata 0xe000/0x2000，app0 0x10000/0x140000，app1 0x150000/0x140000，spiffs 0x290000/0x160000，coredump 0x3f0000/0x10000。
- 原 v1.2.0 编译记录 792077 B (60%)，静态全局内存 47836 B (14%)，不是本项目实测。
- 原 ESP32-S3 2.0.17 `tools/sdk/esp32s3/sdkconfig` 明示 IP_FORWARD 未启用；lwIP NAPT 依赖 IP_FORWARD 和 IP_NAPT，不能只用应用宏绕过预编译 SDK。

原证据：
- https://github.com/qq77858/ESP32/blob/main/projects/LD2410C/docs/build.md
- https://github.com/qq77858/ESP32/blob/main/projects/LD2410C/tools/build.sh
- https://github.com/qq77858/ESP32/blob/main/projects/LD2410C/docs/partition-layout.csv
- https://github.com/qq77858/ESP32/blob/main/projects/LD2410C/tests/v1.2.0-verification.md
- https://github.com/espressif/arduino-esp32/blob/2.0.17/tools/sdk/esp32s3/sdkconfig

须核实候选工具链的实际配置、链接、生成分区表、应用大小和 ESP32-S3 镜像头。分区表一致只是必要条件，不能证明跨 SDK 的原 bootloader 启动与 OTA/回退完全兼容；必须进行实体设备测试。禁止仅以编译结果认定 OTA 或网络转发通过。
