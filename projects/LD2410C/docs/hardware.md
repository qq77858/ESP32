# 硬件、接线和参考资料

ESP32-S3 Super Mini（18引脚版本） + 海凌科 HLK-LD2410C，背靠背叠装，雷达金色天线面朝外并避开 S3 Wi-Fi 天线；电气绝缘。当前四线方案，右侧丝印从电源端按顺序如下：

| S3 | LD2410C |
|---|---|
| 5V | VCC |
| GND | GND |
| 3V3 | 留空，绝勿连接 OUT |
| GPIO13 | RX |
| GPIO12 | TX |

雷达串口 256000、8N1；USB 调试口115200/ASCII。OUT 不接不影响 UART 数据及配置能力，但没有独立 GPIO 状态、硬件中断或 OUT 深度休眠唤醒。
雷达正常 23 字节报告，帧头 F4 F3 F2 F1、帧尾 F8 F7 F6 F5。状态00无人、01运动、02静止、03两者同时。解析失败或超时视为未知。
供电：5V，供电能力满足雷达（厂商要求 >200mA）及 S3 峰值。电池方案使用正规单节锂电池保护及稳定5V升压电源，勿把 4.2V 电池直接接3V3，勿同时接外部5V和USB而无防倒灌电路。

## 官方参考资料
- [海凌科 LD2410C 产品页与资料下载](https://www.hlktech.com/cn/Goods-239.html)
- [LD2410C 串口通信协议 V1.09](https://r0.hlktech.com/download/HLK-LD2410C-24G/1/LD2410C%20%E4%B8%B2%E5%8F%A3%E9%80%9A%E4%BF%A1%E5%8D%8F%E8%AE%AE%20V1.09.pdf)
- [ESP32-S3 硬件设计指南](https://docs.espressif.com/projects/esp-hardware-design-guidelines/en/latest/esp32s3/)
- [ESP-IDF OTA 说明](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/system/ota.html)
- [Espressif esptool v4.9.0 官方发布](https://github.com/espressif/esptool/releases/tag/v4.9.0)
