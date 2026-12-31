# WiFiRepeater 1.0.0 验收及恢复说明

## 1. 原固件基线（已验证，非新固件结果）

仓库基线 c7e196c2e8e2dc5632661627827eb16d82f796bb，原 LD2410C v1.2.0：
- ESP32-S3，4 MiB Flash，DIO 80MHz，PSRAM disabled，USB 硬件 CDC/JTAG、CDC on boot。
- 原 Arduino ESP32 Core 2.0.17；其 S3 标准 SDK 的 `sdkconfig` 明示 `# CONFIG_LWIP_IP_FORWARD is not set`，lwIP NAPT 接口要求 IP_FORWARD 与 IP_NAPT 同时启用。不能把 AP+STA 配网当作网络中继。新固件必须评估启用 NAPT 的兼容工具链（候选 3.1.3，以实际工具链和编译/链接记录为准）。
- 真实原 OTA 镜像 792448 bytes，5 个段；ESP32-S3 chip id=9，段校验和、附加 SHA256 检查通过。SHA256：`6e6dd5ae5ac7a0b93033bd868bc44038fe2592b537ef098a4c72841ce00191bd`。
- 真实原 factory 镜像 857984 bytes；bootloader 14032 bytes（3 个段、芯片及哈希验证通过），partition table 位于 0x8000，六个条目与下表精确匹配，MD5 正确，0x10000 起应用逐字节等于原 OTA。SHA256：`83c428ebcd95b759943f3271f256727c146855f94de928f78854de4ef564b9e5`。
- SHA256 与仓库原 `releases/v1.2.0/SHA256SUMS.txt` 一致；这些是旧固件实物静态验证，不等于新固件构建、跨工具链 OTA 或实际硬件测试通过。

| 分区 | offset | size |
|---|---:|---:|
| nvs | 0x9000 | 0x5000 |
| otadata | 0xe000 | 0x2000 |
| app0 | 0x10000 | 0x140000 |
| app1 | 0x150000 | 0x140000 |
| spiffs | 0x290000 | 0x160000 |
| coredump | 0x3f0000 | 0x10000 |

OTA 应用区容量 1310720 bytes（1.25 MiB），需校验**实际镜像字节数**而非只看编译器的代码空间数字。新固件只可使用应用镜像进行 Web OTA，不能上传 factory、bootloader 或 partitions.bin。保留原雷达项目的历史产物及 NVS；不同应用用独立命名空间，避免覆盖原配置。

原始证据：
- https://github.com/qq77858/ESP32/blob/c7e196c2e8e2dc5632661627827eb16d82f796bb/projects/LD2410C/docs/build.md
- https://github.com/qq77858/ESP32/blob/c7e196c2e8e2dc5632661627827eb16d82f796bb/projects/LD2410C/tools/build.sh
- https://github.com/qq77858/ESP32/blob/c7e196c2e8e2dc5632661627827eb16d82f796bb/projects/LD2410C/docs/partition-layout.csv
- https://github.com/qq77858/ESP32/blob/c7e196c2e8e2dc5632661627827eb16d82f796bb/projects/LD2410C/tests/v1.2.0-verification.md
- https://github.com/espressif/arduino-esp32/blob/2.0.17/tools/sdk/esp32s3/sdkconfig
- https://github.com/espressif/arduino-esp32/blob/2.0.17/tools/sdk/esp32s3/include/lwip/port/esp32/include/lwipopts.h

## 2. 可执行主机检查（不访问设备）

在新项目目录执行原生编译及测试。实际脚本和 CLI/FQBN 版本以 `tools/build.sh` 为准；不得用 GitHub Actions。

独立 QA 校验器作为新项目 `tests/check_source.py`：
```sh
# 合成解析器自测：只检验主机端 QA 逻辑
python3 tests/check_source.py
# 检查源代码结构、原分区 CSV；明确记录真实镜像缺失/NOT_RUN
python3 tests/check_source.py --source source/WiFiRepeater --csv docs/partition-layout.csv --require-source
# 编译产物存在后，指定同次构建的三个文件：
python3 tests/check_source.py --source source/WiFiRepeater \
  --csv docs/partition-layout.csv \
  --partitions <实际新产物.partitions.bin路径> \
  --ota <实际新OTA.bin路径> --factory <实际新factory.bin路径> \
  --require-source --require-artifacts
```
将占位路径替换为实际构建记录中的路径。输出 JSON，对每项 PASS/FAIL/NOT_RUN 单独记录；`--require-artifacts` 使缺失镜像或分区成为非零退出码。

实际二进制校验要求：
1. 真实编译日志包含工具链、FQBN、版本、编译和链接成功；编译使用真实 NAPT API/启用配置，不能用只声明但未链接的函数。
2. 分区二进制按 ESP-IDF partition entry 解码，核对 6 个原条目、地址/长度/类型/flags、MD5、无重叠。
3. 独立 OTA 镜像：S3 header、chip id、app descriptor、段边界/XOR checksum、附加 SHA256 和精确镜像尾部；必须 <= 0x140000。另用实际 esptool 官方工具 image_info 校验。
4. factory：0x0 bootloader、0x8000 分区表、0xe000 初始 OTA 数据、0x10000 app；应用与 OTA 逐字节相同。
5. 打包 SHA256 文件，并从真实交付副本回读验证。禁止用合成镜像、模拟运行或原旧版 BIN 冒充本次固件。
6. QA 静态检查是防漏项筛查，不是 C++ 编译、完整认证验证或 NAPT 证明；主机 parser 负例通过不代表设备端 SDK 校验/回滚通过。

独立主机验证实测：本校验器的 3 组正例（OTA、partition、factory）与 10 组负例均通过；并用原 v1.2.0 真实应用镜像及 factory 验证了新项目 OtaImageGate 的 host test；真实 ESP32 固件烧录及网络测试未执行。

建议实际编译后的 OtaImageGate 验收：
```sh
g++ -std=c++11 -Wall -Wextra -Werror -I source/WiFiRepeater \
    tests/ota_image_gate_test.cpp -o /tmp/wr-ota-host-check
/tmp/wr-ota-host-check <实际新OTA.bin路径> <实际新factory.bin路径>
```
验证单字节、1436/4096 字节和整包输入边界，错芯片、截断、伪 factory、错误 checksum/长度、末尾额外数据等必须拒绝。SDK 对已刷入 app 的 SHA256/签名与启动结果仍需设备侧验证。

## 3. 正式设备验收前准备

以下均为 **NOT_RUN**，只有实体 ESP32-S3 和可控测试网络上的实际记录可变更为 PASS。使用备用测试板优先，不在承担车内人员检测的工作装置上直接替换。先准备原 factory/OTA、固件版本和实机配置备份；明确 USB 数据线、可用端口、BOOT/RST 进入烧录模式的恢复方式。固件切换可能中断原业务，未经设备所有人操作不刷写或重启设备，保持可信局域网。不要公开连接密码、MAC、原始配置或完整日志。实测报告对 SSID/IP/密码适当脱敏。

**发布门禁：** 源码审查、编译、工具链与分区核验、镜像解析和 SHA256 校验通过；首个跨工具链 OTA 仍需独立实体样板机验证。对于仅完成云端检查的候选产物，清楚标明未实测、不得宣称可以无风险直接升级。

## 4. 设备验收矩阵

| 编号 | 操作 | 预期结果及判定 | 当前 |
|---|---|---|---|
| HW01 | 使用测试板先刷原 v1.2.0 factory，确认 Web 登录、当前版本、Flash/OTA 分区；原 OTA 备份可用 | 原设备功能和 USB 恢复可用；记录 bootloader/版本/实际分区布局 | NOT_RUN |
| HW02 | 通过原 Web 上传新 OTA 应用镜像，供电稳定，等待设备验证和重启；通过 USB 日志及 Web 核对实际版本 | 应写入非当前 OTA slot；设备实际从新槽启动，管理端可登录且没有启动循环；跨 SDK/bootloader 兼容须实测 | NOT_RUN |
| HW03 | 断电冷启动、保持原备份不变；确认默认恢复热点及登录凭据，可从 USB 获取初始凭据 | 不开放无保护配置热点；配置持久化；同一设备在可信本地网络恢复 | NOT_RUN |
| NET01 | 上级 STA 连接已授权 AP；下游连接 ESP32 热点 | 实际 AP/STA 同时在线；客户端收到 DHCP IP/掩码/默认网关和 DNS；不因只看管理状态认定 NAT 成功 | NOT_RUN |
| NET02 | 下游向受控上级测试服务发 HTTP 请求，并通过下游 DNS 解析已知测试域名 | 上级收到 NAT 后请求且应答回到客户端；分别验证 TCP、UDP（DNS）、ICMP 及多客户端，不做无授权互联网访问；NAT 状态与真实结果匹配 | NOT_RUN |
| NET03 | 上下游网络故意同子网（受控实验 AP），再改为不冲突网段 | 关闭冲突 NAPT 或切换非冲突网段；界面提示真实状态，不错误宣称转发；恢复后重新验证 DHCP/DNS/NAT | NOT_RUN |
| NET04 | 断开上级 AP 至少 3 分钟，随后恢复；记录重连时间、热点 SSID、客户端连接 | 本地热点仍可管理，网络重连有退避、不频繁抖动；旧 PAT 状态关闭，恢复后实际转发；不承诺保留旧 TCP 会话 | NOT_RUN |
| NET05 | 上级错误密码、删除当前网络、多条配置切换、重启以及修改热点配置 | 错误提示可用，不无限重启；热点可恢复；配置变化延迟应用，已保存数据持久化；AP 修改后能以新凭据重新连接 | NOT_RUN |
| NET06 | 上级 DNS/GW 变化，冷启动、续租、重启路由器 | 下游重新获取正确 DNS/配置；客户端实际解析和连接受控目标。已连接客户端是否须 DHCP 续租须记录 | NOT_RUN |
| NET07 | 已授权客户端依次连接/断开 AP，核对管理端客户列表 | 列表显示实际关联设备 ID/MAC，可选 IP（未分配显示未知），数量及时更新；未登录 GET /api/clients 拒绝。不得伪造实时流量或设备名；实测日志脱敏 MAC/IP | NOT_RUN |
| NET08 | 可控故障注入使 AP 首次启动失败或临时不可用（不改用户实机），取消故障 | 主循环继续运行并按退避重试，AP 恢复后管理页正常登录，失败时无开放/无认证热点，未启用 NAPT 前不得宣称转发；不可用时 USB 日志给出诊断、仍可恢复 | NOT_RUN |
| SEC01 | 在未登录或错误密码下请求管理页及 **全部** API（含不存在路径/OTA upload） | 401/拒绝，响应不显示 SSID/令牌/凭据或开始刷写 | NOT_RUN |
| SEC02 | 登录后分别发送无 CSRF、错误 CSRF、过期 token 的所有变更请求/scan/OTA | 403，NVS/网络/OTA 状态无改变。正确 token 仅授权当前会话；重启后旧 token 失效 | NOT_RUN |
| SEC03 | POST 重复参数、空或超限 SSID/密码、控制字符、HTML/特殊字符；测试非法 Origin 与跨站构造请求 | 非法项拒绝，动态 SSID/错误信息按纯文本显示，无 XSS、无密码回显或日志泄露；跨站无合法 token 不执行 | NOT_RUN |
| SEC04 | STA/AP 侧分别访问，检查管理 HTTP 不对公网映射 | 只用于可信局域网；HTTP Basic 不是加密，不宣称 TLS。记录真实暴露边界 | NOT_RUN |
| OTA01 | 合法新 OTA 由 Web 上传（至少验证后续版本更新一次），监视槽位及重启 | 仅写非运行槽，完整校验后才切换，成功重启新版本并保留网络配置；页面在重启前确认校验、结果未知要人工核对 | NOT_RUN |
| OTA02 | 分别构造错误芯片、factory、零长度、超分区、错误身份/重复 multipart 字段、缺/错 X-Firmware-Size | 请求拒绝或提示明确错误；运行版本和启动选择不变；可继续使用管理界面，随后合法升级可正常执行 | NOT_RUN |
| OTA03 | 上传缺尾/中途断连、损坏 checksum、仅改应用末尾附加 SHA256 (XOR 不变) | 完整性失败，不能切换到坏镜像，已写入的部分镜像不得启动；实际证明 SDK 执行 SHA256 校验 | NOT_RUN |
| OTA04 | 安全实验环境验证升级过程中管理请求、热点配置与并发请求；上传完成前断电 | 必须拒绝并发危险变更；不把客户端超时解释为升级成功；恢复后确认可访问当前可启动镜像。仅在可恢复测试板实施电源中断测试 | NOT_RUN |
| OTA05 | 当前新固件通过 Web 回传历史原 v1.2.0 OTA，确认原业务和原配置，再将新固件重新升级 | 双向切换需真实启动成功；旧、新 NVS 业务隔离。factory 不用于 OTA；USB 恢复有记录 | NOT_RUN |
| OTA06 | 核查实际 bootloader rollback 配置与应用启动状态；如果启用，再在受控测试板验证失败启动回退 | 仅当实测支持时宣称自动回滚；否则标注未启用/未验证，USB 有效恢复作为必备路径 | NOT_RUN |
| UI01 | 手机/PC 浏览器，窄屏、键盘/触摸操作；登录、扫描、配置、错误提示、离线重连、上传重启 | 无外部网络依赖/乱码/错位，基本操作完整；XHR/timeout 清楚提示未知，不自动重复刷写；NAT unavailable 与实际状态一致 | NOT_RUN |
| PERF01 | 至少两个下游客户端持续访问受控目标、传输/断线恢复及 DHCP 循环，记录空闲内存和温度/稳定性 | 无崩溃、可管理、无无限重启，以实际速率、延迟、丢包和测量环境记录；不事先承诺特定吞吐量或商用级长期运行 | NOT_RUN |

## 5. 交付与恢复

以实际版本目录和 hash 为准，OTA 与 factory 分明，发布操作由设备所有者实施。升级结果未知时不要连续重传；先等待重新启动并检查版本、管理地址/凭据、串口日志。若无法启动或访问恢复热点，停止自动尝试，使用 USB 进入 bootloader，按原有仓库烧录方式及经过核验的对应 factory 恢复；原 NVS 是否保留取决于恢复方式和实际设备，切勿未经备份擦除整片 Flash。严禁以“已编译”“网页可打开”作为实际 NAPT、OTA、自动回滚或用户设备验收通过的证据。

验收记录填报：测试日期/固件版本+Git SHA/工具链和设备板型版本/固件 SHA256/测试网络和前置条件/执行步骤/预期结果/真实结果/错误与脱敏日志/结论/未验证项和解决方案。

## 6. RC3 增量验收：Wi-Fi 发射功率上限与管理密码变更

RC3 的功率设置是**驱动配置的最大发射功率上限**，不是实测 EIRP/实际发射功率，更不是 RSSI 或保证网络性能。Espressif ESP-IDF v5.3.2 的 `esp_wifi_set_max_tx_power` / `esp_wifi_get_max_tx_power` 单位为 0.25 dBm，11/15/18/20 对应 44/60/72/80。不能设定地区/法规参数以追求高功率；驱动、区域政策、物理层、射频速率和硬件均可能限制实际功率。驱动回读低于请求时如实报告，不将其当失败的测量数据或宣称已达到请求功率。官方 `wifi_country_t.max_tx_power` 本身会被上述 setter 更新，不视为独立监管上限。来源：https://github.com/espressif/esp-idf/blob/v5.3.2/components/esp_wifi/include/esp_wifi.h 。

新增私有凭据不得进入公共 Git 源码、版本产物、编译清单、日志或测试数据；通用 RC3 不内置私人密码。密码变更记录保存在原 `wr-sec/admin_v2` 单 NVS 记录，保留已消费 provisioning IDs。升级到支持此记录的新通用固件应继续读取；降级到 RC1 或原雷达固件可能使用该固件原凭据，擦除或回退 NVS 可能丢失历史记录，不能宣称跨任何降级/擦除仍生效。

| 编号 | 设备操作 | 预期结果及判定 | 当前 |
|---|---|---|---|
| TX01 | 管理页依次选择 11、15、18、20，以及 11→20；读取真实设置状态 | 仅四组选项；API 设置参数正确，低值后可重新提交较高合法值；显示保存请求值及驱动实际回读上限，注明非测量；驱动较小返回值如实报告 | NOT_RUN |
| TX02 | 无认证/错 CSRF、重复、未知/非精确 dbm、参数 0、-1、21、超长值；OTA 期间变更 | 请求拒绝，不改变 NVS/驱动；20 以上无入口，OTA busy 返回明确状态 | NOT_RUN |
| TX03 | 设定新值后重启、断电冷启动、重连上级 AP 或 AP 重启 | 在 Wi-Fi 启动后重施经保存的请求值并核对实际驱动状态；旧 RC2 网络配置布局保持、热点和上级网络信息不丢失，不频繁写 NVS | NOT_RUN |
| TX04 | 在受控测试环境模拟 driver setter/getter 失败、低于请求的上限、国家策略变化；不修改地区策略、不绕过法规 | 上限失败/不可获得时明确标记未确认；实际回读低值保留，未报告/未知不伪装 0 或 20；不保证任一地区可用功率，不把 RSSI 写成功率 | NOT_RUN |
| TX05 | 人工故障注入 NVS 写入失效或读回冲突 | 明确区分“已保存配置”和实际驱动状态；不谎报保存成功；恢复后能核对实际值与保存值；旧网络配置不因新增独立功率键破坏 | NOT_RUN |
| PW01 | 登录为 admin，变更密码；用旧密码、新密码、旧 CSRF、新 CSRF 分别请求管理 API | 仅正确当前密码和合法新密码允许变更；成功提交后旧 Basic 和 CSRF 立即失效，新密码重新登录取得新 token；无密码/token 通过错误正文泄露；浏览器不自动重复请求 | NOT_RUN |
| PW02 | 无认证、错 CSRF、错当前密码、新密码过短/同旧、重复字段、控制字符；OTA busy 期间申请 | 明确拒绝，原密码及凭据历史不变；UI 清空密码框，无 plaintext 日志与错误响应回显 | NOT_RUN |
| PW03 | 修改成功后验证当前热点仍以原 Wi-Fi 密码关联，重启再次测试；确认原上级网络配置及原雷达命名空间未改动 | Web admin 密码与既存 AP 密码分别管理，原 AP 和上级网络配置不因修改 admin 而改变；首次无 AP 持久配置的设备应按明确的初始化规则处理 | NOT_RUN |
| PW04 | 使用私有测试固件在备用设备一次配置，之后网页变更 admin；重新刷入同一个私有配置镜像，再升级通用 RC3 | 旧私有配置 ID 仍为已消费，新密码经重启和通用升级保留；原配置密码不能重新覆盖；仅由设备所有者处理个人私有镜像 | NOT_RUN |
| PW05 | 模拟 NVS set/commit/readback 失败、已存在记录损坏/丢失、供电中断；保持 USB 恢复路径 | 不允许半写入记录或不明状态继续管理认证；提交结果不明须人工复核重启后实际密码。不能把前端 503 或超时视为一定没修改，也不自动重试 | NOT_RUN |

RC3 主机测试应在**通用源码**中进行，不能运行在包含 PrivateProvisioning.h 的目录。独立 `tests/security/run-security-tests.sh` 包含通用版本和仅有无敏感意义的测试固定值版本；测试 RF 活跃或关闭时随机数调用、NVS（mock）行为、旧密码/CSRF 撤销和已消费配置 ID 保留。这些仅验证逻辑；真正 NVS 掉电、设备监管域、驱动读回、Web 浏览器相容性和实体 OTA 均需实机验证。

## 7. RC4 静态页面压缩增量

| 编号 | 实际设备测试 | 预期 | 当前 |
|---|---|---|---|
| ZIP01 | 使用 Chrome/手机浏览器登录，检查 HTTP 200、Content-Encoding、页面完全渲染及全部管理操作 | gzip 由浏览器解压，所有原 RC3 功能可用；无脚本错误或外部依赖 | NOT_RUN |
| ZIP02 | 同一授权会话使用 `Accept-Encoding: identity` 或不提供该头获取根页面 | 返回同一原始 UTF-8 字节；gzip 被禁止时不返回 gzip | NOT_RUN |
| ZIP03 | 未认证、错误密码、低可用堆条件、持续重复访问根页面 | 不泄露管理页或凭据；内存不足明确报错且原 API 仍可访问；无重启或内存持续泄漏 | NOT_RUN |
| ZIP04 | 用 RC3 已修改过的管理密码、热点及上级配置进行 RC4 OTA | 原配置与密码保留、原槽布局不变；新版本实际启动，所有原回归矩阵保留 | NOT_RUN |
