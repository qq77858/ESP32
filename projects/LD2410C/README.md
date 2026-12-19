# ESP32-S3 + LD2410C 人体存在检测

当前版本 **v1.2.0**：新增独立三维雷达空间视图，保留局域网管理、蓝牙开关、Web OTA 和防抖配网恢复。

## 目录
- [source](source)：当前固件（Arduino ESP32）。
- [docs](docs)：接线、使用、编译、网络策略和参考资料。
- [tools](tools)：Windows 烧录、备份、官方 esptool 下载及构建脚本。
- [releases](releases)：各版本的已编译镜像及 SHA256。
- [tests](tests)：测试源码及验证记录。
- [archive](archive)：既有版本源代码及说明。

## 使用
- 初次 USB 烧录：[v1.2.0 factory 镜像](releases/v1.2.0/LD2410C-v1.2.0-factory.bin)，运行 tools/flash.bat（工具首次使用自动下载并校验官方 Windows esptool）。
- 已安装 v1.1.0–v1.1.2 Web OTA：在局域网管理页上传 [v1.2.0 OTA 应用镜像](releases/v1.2.0/LD2410C-v1.2.0-OTA.bin)，无需 USB。
- 初次配网、认证、管理页面及恢复方法：[使用说明](docs/usage.md)。
- [硬件接线与资料](docs/hardware.md)；[网络策略](docs/network-policy.md)；[构建与验证](docs/build.md)。

- [雷达蓝牙控制](docs/radar-bluetooth.md)。

- [三维雷达视图](docs/radar-view.md)。

## 版本记录
- v1.0.0：串口诊断、标准协议解析。
- v1.1.0：Wi-Fi 配网、局域网管理、A/B OTA、事件日志。
- v1.1.1：受控重连、持续失败判定、热点开启/关闭防抖、冷却和活动客户端保护；现有 OTA 分区及 NVS 配置兼容。

- v1.1.2：蓝牙开关、ACK 校验、雷达重启及恢复报告确认、失败清理、最后成功设置记录。

- v1.2.0：三维距离层、俯视/侧视、安装参数与车内空间模型；只读，不修改雷达配置。

验证边界：已真实编译、进行离线协议/策略测试及镜像校验；未在实体设备上实测 Wi-Fi 热点切换、OTA 或故障回退。当前页面使用 HTTP Basic Auth 与会话令牌，仅可信局域网使用，不允许直接暴露公网。
