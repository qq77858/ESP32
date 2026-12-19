# 构建与验证

安装 arduino-cli 后添加 ESP32 官方板卡索引：
https://espressif.github.io/arduino-esp32/package_esp32_index.json

```sh
arduino-cli core update-index --additional-urls https://espressif.github.io/arduino-esp32/package_esp32_index.json
arduino-cli core install esp32:esp32@2.0.17 --additional-urls https://espressif.github.io/arduino-esp32/package_esp32_index.json
bash tools/build.sh
g++ -std=c++11 -Wall -Wextra tests/network_policy_test.cpp -o /tmp/network-policy-test
/tmp/network-policy-test
```

构建参数：ESP32S3 Dev Module、硬件 USB CDC/JTAG、CDC on boot、4MB Flash、DIO 80MHz、禁用 PSRAM、默认双 OTA 分区。
应用 .ino.bin 是 OTA 镜像；factory 镜像由 esptool merge_bin 组合 0x0 bootloader、0x8000 partitions、0xe000 boot_app0、0x10000 app。详见 partition-layout.csv。每次构建记录编译版本、固件大小、SHA-256及测试结果。
Windows 烧录脚本首次下载官方 esptool v4.9.0 并校验官方归档 SHA256，不要求 IDE 或 Python。
