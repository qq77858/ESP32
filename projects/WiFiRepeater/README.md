# WiFiRepeater（ESP32-S3）

独立的 Wi-Fi IPv4 NAT 中继固件。目标硬件：ESP32-S3、4 MB Flash、无 PSRAM、原 LD2410C v1.2.0 双 OTA 分区布局。与 LD2410C 业务独立，无雷达驱动、无 GPIO 依赖。

## 版本与安全边界

- 原 Arduino-ESP32 2.0.17 的 ESP32-S3 标准预编译 SDK 未启用 IP 转发/NAPT，不足以实现中继。项目必须使用经构建验证的 NAPT 能力工具链；只看 AP+STA 已连接不能认定可转发。
- 实际构建及设备验证结果以 `tests/` 记录为准。没有设备测试前，不承诺当前设备 Web OTA 的跨工具链启动兼容、自动回滚、转发性能或长期可靠性。
- 管理页面为本地 HTTP，仅供可信私有网络；不要映射至互联网，使用独立强密码，不公开配置及设备信息。
- 首次刷入与故障恢复用 factory 镜像；切换原固件或后续在线升级，仅使用经核验的应用 OTA 镜像。两者不可混用。不经用户操作不自动刷写。

## 目录

- `source/WiFiRepeater/`：独立 Arduino sketch 和实现模块。
- `tools/`：可复现构建脚本。
- `tests/`：主机侧及构建验证记录。
- `docs/`：设计、安全约束、实际设备验收说明。
- `releases/`：只有通过实际镜像校验的构建产物才可存入；未验证的产物不得标记正式可用。

## 使用

原固件：先获取其 USB 串口 `info` 所示的本地管理凭据，连接管理网络。新固件保留独立配置和 Web OTA。切换前保留原 factory/OTA 镜像及适用的设备配置备份，并准备 USB 恢复方式。配置新固件时，设定上级 Wi-Fi SSID 与密码，检查 AP 网段不得与上级同网段；连接下游 AP 并确认实际连通性。如果没有 NAPT 可用或上级 Wi-Fi 断开，页面应说明原因，不把仅有 AP 配网误标为中继成功。

详见 `docs/ACCEPTANCE.md`。本项目不会启动 GitHub Actions。

## 云端复现构建

从仓库的 `wifi-repeater` 分支拉取完整目录，在 Linux x86_64 上使用独立工具链目录。已选择官方 Arduino CLI 1.1.1 和 Arduino ESP32 Core 3.1.3，后者的实际 S3 SDK 启用了 NAPT。`tools/setup-toolchain.sh` 使用官方锁定资产 SHA-256，准备软件并输出以下环境参数（实际批次已完成工具链安装；包装脚本本身为可复现候选）。

```bash
cd projects/WiFiRepeater
TOOLCHAIN_ROOT="$PWD/.wifi-toolchain" bash tools/setup-toolchain.sh
export ARDUINO_CLI="$PWD/.wifi-toolchain/bin/arduino-cli"
export ARDUINO_CLI_CONFIG="$PWD/.wifi-toolchain/arduino-cli.yaml"
export ARDUINO_DATA="$PWD/.wifi-toolchain/data"
bash tests/run-host-tests.sh
python3 tests/network_policy_test.py
VERSION=v1.0.0-rc1 OUT_DIR="$PWD/build-output/v1.0.0-rc1" bash tools/build.sh
```

`build.sh` 拒绝覆盖旧输出目录，使用干净的独立构建目录；锁定 S3、4MB 和默认双 OTA 分区，验证原发布镜像 SHA，比较实际分区表和 OTA metadata 初始镜像，检查 app/bootloader 芯片、长度、校验和及附加哈希。工具链缓存仅作为构建依赖，不提交到 Git。

## 当前能力范围

- 上级 Wi-Fi 扫描（异步）、最多四组配置、自动切换与防抖重试，受保护管理热点、AP+STA。
- IPv4 NAPT 和 DHCP 下发上级 DNS、网段冲突自动迁移（客户端可能需要重新连接），实际状态与终端 MAC/RSSI/DHCP IP 枚举。无测量值时显示不可用；未实现真实按终端流量计量、限速、透明二层桥接或 IPv6 转发。
- 通过只读方式尝试首次继承原固件 Wi-Fi 与管理配置；之后独立 NVS，不修改原业务数据；本地 Basic Auth、CSRF、仅应用镜像 Web OTA。设备启动、真实中继与跨工具链 OTA 仍必须实机验收。

### RC2（个性化凭据支持）

RC2 添加一次性私有初始密码配置，普通版本仍无固定公开口令；个性化输入及镜像不纳入公开 Git 版本产物。后续普通 RC2 固件优先读取已存的自定义凭据，原雷达命名空间只读。凭据与最多 16 个部署回执存于单条 NVS 记录，已用的回执不重复设置。擦除 NVS、恢复较早 NVS 备份或降级到 RC1/旧雷达固件后，不保证保留个性化密码及回执。详见 `docs/PRIVATE-PROVISIONING.md`。

### RC3（管理功能增量）

增加 11/15/18/20 dBm 发射功率上限配置及驱动实际读回、管理页自主修改管理员密码。保留 AP 密码独立、Web OTA 和原双 OTA 分区。详见 `docs/RC3-POWER-AND-ADMIN.md`。跨原固件 OTA、TX 功率实测及 NVS 掉电状态仍需实体设备验收。

### RC4（无损减小管理页面占用）

构建期 Gzip，保持 RC3 管理页面 UTF-8 字节和全部原有功能；不接受 Gzip 的客户端使用设备端解压输出。原分区、NVS、管理鉴权、OTA 验证逻辑不改。详见 `docs/RC4-LOSSLESS-SIZE.md`。

### RC5（已保存 Wi-Fi 自动切换修复）

修正连接失败后按单个 SSID 递增退避、连接未完成时 SDK 取消不可靠的问题。管理页支持直接连接已保存网络（无需再输入密码）、扫描排队和中文连接状态。保留原 NVS 格式、AP 设置、发射功率、管理密码及 Web OTA。详见 `docs/RC5-RECONNECT.md`。
