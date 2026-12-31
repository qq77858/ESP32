# WiFiRepeater v1.0.0-rc1（实机待验收）

本次在原生 Linux 云环境使用 Arduino CLI 1.1.1、官方 ESP32 Arduino Core 3.1.3（ESP-IDF 5.3 系列）、S3 4MB DIO 80MHz 默认双 OTA 分区完成独立固件真实构建。旧版 2.0.17 标准 S3 SDK 不具备 NAPT，本次实际 SDK 配置与最终 ELF 转发符号均已核验。

- OTA app：979,728 B，容量 1,310,720 B，剩余 330,992 B；编译器程序量 979,620 B（74%）、全局 RAM 46,148 B（14%）。
- factory：1,045,264 B；bootloader、分区表、boot_app0、应用组件及偏移核验通过。
- 原固件分区表和 boot_app0 与本次实际构建逐字节一致；芯片 ID、Flash mode/size/speed、最小/最大芯片 revision 和 appended hash 字段一致；应用、bootloader checksum 与附加哈希通过。
- 新固件实际 OTA 镜像也通过项目独立 Python 检查及 C++ 流式解析测试；factory 被 app 流式验证器拒绝。所有十个编译源码 SHA256 与构建清单一致。
- 网络纯辅助函数 15 项断言、主机侧 Web 路由和 UI VM 测试通过；9 条管理路由静态检查通过。

## 使用和恢复

1. 仅在普通可信局域网或备用 ESP32-S3 测试板上先验证，不要拿正在承担车载监测任务的唯一设备直接试验。确认原设备为 ESP32-S3 4MB 与双 OTA 分区；准备原 v1.2.0 factory、串口/USB 恢复工具及必要配置备份。
2. 从原 Web OTA 页面上传 **应用 OTA BIN**（不是 factory）前，核对文件名、长度及 SHA256。跨 SDK 的原 bootloader 实际启动没有设备证据，不能保证成功/自动回退；如需更保守的测试，备用板先使用本版本 factory USB 完整烧录。
3. 升级后设备将显示 `Repeater-XXXXXX` 管理热点。原配置可在首次迁移时读取继承；新项目独立存储。无法进入管理页时，通过 115200 的 USB 串口输入 `info` 并回车查看本地管理状态。初次设置的凭据来自原固件或新安全随机值，仅在本机控制台查看，不转发给他人。
4. 登录后设置上级 Wi-Fi，检查 NAPT 已启用、DNS/DHCP、下游客户端列表，然后用一个真实客户端验证 DNS、HTTP(S) 连通、断网/重连、重启配置持久化以及下一版 OTA。上级与下游网段冲突时，管理 IP 可能迁移；客户端需要重新连接或续租。
5. 如设备未启动、失联或无法恢复，使用 USB 恢复原始完整 factory 镜像。新 factory 换了 bootloader，不能保证旧 SDK 的 app 能从新版 bootloader 正常启动。

RC1 是真实编译、镜像与主机测试通过的候选版。没有执行物理设备上的无线转发、跨 SDK OTA、断电回退、吞吐或热稳定性测试；不标记正式完成。支持 IPv4 NAT 中继及 MAC/IP/RSSI 枚举；无逐客户端流量计数、IPv6、QoS 或跨网段发现保证。使用 HTTP Basic 鉴权，仅限可信私网，不暴露公网。

校验：见 SHA256SUMS.txt；详细验收清单在 `docs/ACCEPTANCE.md`。独立 `tests/rc1-binary-qa.json` 中 native_esp32_compile=NOT_RUN 指该 Python 检查器没有调用编译器，不否定本目录真实 `compile.log` 的成功结果。
