# ESP32-S3 + LD2410C 四线诊断固件 v1.0.0

适用：ESP32-S3 Super Mini，原生 USB CDC，LD2410C 已恢复默认串口速率 256000。
硬件假定：SPI Flash >=4MB、DIO 模式，无需 PSRAM。固件不使用 Wi-Fi、OUT 或雷达配置命令，仅诊断串口接收及解析。
本固件是新写的诊断程序，会覆盖原有 ESP32 应用及分区表。没有原有程序源码，请先备份。

|雷达|S3|
|---|---|
|VCC|5V|
|GND|GND|
|TX|GPIO12|
|RX|GPIO13|
|OUT|悬空，不得接 3V3|

## Windows 使用（无需 Arduino IDE / Python）

1. 解压到本地文件夹；关闭串口助手。连接 ESP32-S3 Type-C USB。
2. 按住 BOOT，短按 RST，再松开 BOOT，进入下载模式。在设备管理器查看 COM 号，可能和运行时 COM5 不同。
3. 建议先双击 backup.bat，输入实际 COM 号备份原始 Flash；备份失败时不要覆盖现有固件，除非明确接受风险。
4. 双击 flash.bat，输入实际 COM 号并确认。脚本将合并镜像烧录到 0x0，不主动执行整片擦除。镜像覆盖启动加载器、分区表、应用等对应范围。
5. 成功后按 RST。打开串口助手，选择运行时 COM 号，115200，8N1，ASCII 接收。
6. 将完整 JSON 日志复制发给我。每秒输出一行，包括 UART 收到的累计字节数、有效帧数、丢弃字节数、最新雷达数据和本秒原始 HEX 样本（最多64字节）。
connected=false 表示最近2秒没有有效数据；present=null 表示未知，不能当作无人。
本程序未对雷达写入任何配置。

如原固件需要恢复，应保存好完整备份，并用匹配芯片的工具从0x0恢复；如使用 Flash 加密或安全启动，由原项目维护方式恢复。

## 编译
Arduino ESP32 core 2.0.17；FQBN:
esp32:esp32:esp32s3:USBMode=hwcdc,CDCOnBoot=cdc,FlashSize=4M,FlashMode=dio,PSRAM=disabled,PartitionScheme=default

完整二进制：LD2410C-Diagnostic-v1.0.0-merged.bin，烧录地址 0x0。
Windows esptool.exe v4.9.0 来自 Espressif 官方 GitHub Releases，下载归档 SHA256 已核对：
8e66e686341eddf8c56f4df77288098680c6251e6d98750992798a5f4e87354b
https://github.com/espressif/esptool/releases/tag/v4.9.0
许可证见 tools/LICENSE。

测试：编译成功，用户提供的 23 字节报文解析通过，错误帧及重新同步测试通过，ESP32-S3 镜像校验通过，合并偏移校验通过。未连接实体开发板，未实际烧录或测试 Windows 批处理。

离线解析测试（在支持 g++ 的环境）：g++ -std=c++11 -Itests tests/test.cpp -o test && ./test
