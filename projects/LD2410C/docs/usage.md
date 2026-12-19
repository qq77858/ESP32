# LD2410C ESP32-S3 v1.2.0 — 局域网管理与 Web OTA

## 1. 首次迁移（仅此一次）
硬件：ESP32-S3 Super Mini，Flash >=4MB、DIO、不要 PSRAM；雷达 VCC→5V，GND→GND，TX→GPIO12，RX→GPIO13，OUT 不接。
先保留旧固件备份；此版本会替换原程序及分区表。关闭串口助手，进入 BOOT 下载模式（按住 BOOT、短按 RST、松开 BOOT），运行 tools/flash.bat，输入下载模式实际 COM 号。烧完按 RST。
**flash.bat 对应 LD2410C-v1.2.0-factory.bin，地址 0x0。该文件只用于 USB 烧录，不用于网页 OTA。**

## 2. 第一次配网
1. 使用串口助手，运行时 COM 号，115200、8N1、ASCII，发送 info 加回车/换行。
2. 完整 JSON 返回 device（例如 Radar-XXXXXX）、setup_password（设备随机生成的16位密码）、admin_user（admin）、lan_ip。记录密码；这也是管理页面密码，重启及 OTA 时通过 NVS 保留。
3. 手机或电脑连接 device 名称的 Wi-Fi 热点，密码为 setup_password。热点 IP 为 192.168.4.1。
4. 浏览器访问 http://192.168.4.1/，用户名 admin，密码 setup_password。
5. 在网络设置输入 2.4GHz 路由器 Wi-Fi 和密码，保存。连接成功后界面显示 DHCP 分配的局域网 IP，连续联网稳定至少90秒且热点开启至少120秒后自动关热点（活跃客户端会延迟）。记下 LAN IP 后切回原有家庭局域网，使用 http://该IP/ 登录（相同凭据）。
6. 后续正常开机仅 STA 联网，连续失败至少60秒、至少3次尝试且满足冷却才开启恢复热点；恢复联网后按稳定连接策略关闭。也可尝试 http://Radar-XXXXXX.local/（mDNS 是否可用取决于网络/系统），或路由器 DHCP 列表查找 IP。
运行中长按 BOOT 5秒可开启恢复热点，不清除 Wi-Fi；重新配网或重启后恢复正常策略。在开机/复位时不要长按，避免进入下载模式。

## 3. 后续无线升级
浏览器登录局域网管理页，固件升级选择 LD2410C-v1.2.0-OTA.bin（可用来验证更新），或之后版本的 *-OTA.bin，点击上传并升级。文件必须为 ESP32-S3 应用镜像；拒绝 merged/factory 完整烧录镜像，以及超出分区容量的文件。
固件用两块 0x140000 的 app 分区，验证应用头、上传长度、写入结果并由 Update / ESP-IDF 判断镜像可引导性后切换槽，成功后自动重启。升级过程保持供电，约20~30秒后重新登录页面确认版本。此版源码中的 pending-verify 自检以网络可用为准，在 SDK/启动加载器支持回滚时确认新镜像；超过120秒无网络可尝试回退。此行为尚未实体测试，不保证所有故障都能自动恢复。
所有后续 OTA 固件需保持相同分区布局、保留 OTA 与 Wi-Fi 配置兼容性。OTA 不修改 bootloader/分区表。特殊故障、修改分区等仍可能需要 USB。

## 4. 功能与安全
- 局域网 Web 页面：人体状态、运动/静止距离与能量、UART 字节/有效帧计数、版本、网络设置、OTA。
- 串口只打印状态及事件变化，主动发送 status / info 可以查询完整 JSON，不再每秒刷日志。
- Wi-Fi 密码存在 ESP32 NVS，未启用 NVS 加密；页面采用每设备随机密码、HTTP Basic Auth、随机会话令牌检查、仅可信局域网使用。HTTP 不使用 TLS，未实现签名升级；不要端口映射或暴露公网。不要共享 setup_password。
- 本版支持 Web 控制 LD2410C 蓝牙开关（详见 radar-bluetooth.md）；不修改灵敏度、距离门等其他配置。

## 5. 编译验证
Arduino ESP32 core 2.0.17，esp32s3，USBMode=hwcdc,CDCOnBoot=cdc,FlashSize=4M,FlashMode=dio,PSRAM=disabled,PartitionScheme=default。具体网络状态机详见 network-policy.md。
Windows esptool.exe v4.9.0 由 tools/download-esptool.ps1 从 Espressif 官方发布包下载并校验归档 SHA256；许可证在 tools/esptool-LICENSE。
验证：编译成功，雷达解析样例/错误帧测试通过，JavaScript 语法检查通过，镜像校验/分区尺寸/合并偏移验证通过。未连接实体设备，尚未验证实际 Wi-Fi 配网、HTTP OTA 传输、回滚与 Windows 烧录流程。

## 雷达空间视图

管理页面点击「打开 3D 雷达视图」，或访问 `/radar`。详情见 [三维雷达视图](radar-view.md)。
