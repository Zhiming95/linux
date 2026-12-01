# VisionSix2 当前未验证项清单

日期：2026-11-12（状态更新至 2026-11-19）

目标板：VisionFive 2 v1.3B

原则：本清单只登记真实开发板尚未闭合的功能。驱动编译、节点出现、
provider probe、QEMU 结果和官方 BSP 一致性均不能替代板端数据功能验证。
缺少外设或人工条件的项目记录为 `WAIT_HARDWARE`，不登记为失败或通过。

## 1. 尚未完成核心功能验证

| 阶段/模块 | 当前边界 | 尚缺验证 | 条件 |
| --- | --- | --- | --- |
| S7 MMC0/eMMC | MMC1/MicroSD 已通过 | eMMC 身份、枚举、读写哈希、热插拔适用性 | `WAIT_HARDWARE`：eMMC 模块 |
| S9 SoC USB0 device/OTG | PCIe0/VL805 USB3 host 存储路径已限定通过 | 主机端枚举、双向传输、device/host 角色切换、恢复 | 需确认 USB-C 连接和角色路径 |
| S20 PCIe1/M.2 NVMe | PCIe0/VL805 已验证 | PCIe1 link、NVMe 枚举、MSI/DMA、只读及文件读写哈希 | `WAIT_HARDWARE`：专用 NVMe |
| S21 Linux 显示控制器 | VOUT 资源不等于画面通过 | DRM connector、模式、连续画面和恢复 | `WAIT_HARDWARE`：显示器 |
| S23 MIPI DSI | 未验证 | panel 身份、lane/时序、供电、连续画面和恢复 | `WAIT_HARDWARE`：兼容屏 |
| S24 DisplayPort | 适用性未关闭 | 先确认 SoC/板卡是否存在真实 DP 输出路径；存在才做显示验收 | 需官方硬件依据 |
| S25 I2S/TDM/PWMDAC | 未完成音频数据功能 | PCM/DMA 映射、播放/采集、采样参数、连续性 | `WAIT_HARDWARE`：音频端点/仪器 |
| S26 Codec/声卡 | codec 型号和路径未完整验收 | 播放、录音、音量控制、供电和时钟 | `WAIT_HARDWARE`：已识别 codec |
| S27 SPDIF | 未验证 | 数字音频输出、格式和连续性 | `WAIT_HARDWARE`：接收器/逻辑分析仪 |
| S28 MIPI CSI | 未验证 | sensor 身份、I2C/供电/时钟、格式、连续完整帧 | `WAIT_HARDWARE`：兼容摄像头 |
| S29 ISP | 无真实 CSI 输入闭包 | 图像处理、格式转换、连续帧、错误恢复和样张 | 依赖 S28 |
| S32 PWM | 缺真实波形证据 | 频率、占空比、disable 后电平 | `WAIT_HARDWARE`：示波器/逻辑分析仪 |
| S34 外部 CAN/CAN FD | CAN0/CAN1 495 kbit/s 内部回环各 10/10 通过 | 外部双向帧、ACK、终端匹配、错误恢复、CAN FD 能力 | `WAIT_HARDWARE`：两个 3.3 V CAN 收发器 |

## 2. 已限定通过但仍未闭合的项目

| 阶段/模块 | 已有实板证据 | 保持开放的边界 |
| --- | --- | --- |
| S8 双 GMAC | eth0、eth1 单口 carrier/1Gbps/双向通信 | 双口并发、长时间 TCP/UDP、两口独立拔插恢复、跨重启命名 |
| S9 USB3 host | 5000 Mbps、UAS、5 GiB 读压测、文件写回哈希、热插拔 | suspend/resume、更多介质；结果不覆盖 SoC USB0 |
| S10 UART1-5 | 每路物理回环，9600/57600/115200/230400 波特率通过 | 独立 peer 波特率精度、RTS/CTS、五路同时工作、PM/lifecycle |
| S11/S12 pinctrl/GPIO/LED | provider、LED 控制及实体规律闪烁 | 普通 GPIO 输入、IRQ、电气电平和完整 mux 冲突回归 |
| S15 电源域 | provider/probe 和部分消费者启动 | 各消费者 runtime suspend/resume、恢复后数据及功耗测量 |
| S16 Watchdog | 设置、喂狗、停喂及三次连续真实停喂复位/恢复 | reset-cause、系统 suspend、特殊参数；重复复位边界已于 2026-11-13 关闭 |
| S17 RTC | 读写、tick、alarm、重绑限定通过 | warm reboot 在当前 2026-11-10 SPL 上复验仍为 `FAIL/OPEN`，且 Linux GPIO/SBI 两条 restart 路径均不能保持；已收敛为 firmware/reset-owner blocker。断主电保持和 suspend wake 待人工 |
| S18 SPI | SPI0 MOSI/MISO 外部回环 24 组合限定通过 | 真实 slave、CS 波形、DMA、其它 SPI 控制器和故障恢复 |
| S19 QSPI NOR | gd25lq128d 识别、指定 4 KiB 只读一致、普通重启、空闲 5/5 与活动只读 remove/reprobe。2026-11-19 实板混合并发只读 40/40，runtime PM `suspended → active → suspended` 且内容一致 3/3 | 任意范围、写/擦除、system suspend；未经安全区域授权不执行写擦除 |
| S22 HDMI | **PASS（本屏、本模式）**。EDID 256 bytes，3440×1440@50 正常显示，Buildroot 本地控制台正常。用户确认追加拔插后画面正常，串口记录同次启动下多次重设 266.57 MHz，最终 `connected`、EDID 可读 | 未逐轮采集拔出状态；未覆盖其他显示器和长期压力。见 报告（BSP 实验仓库 `docs/training/visionsix2-s21-s22-hdmi-debug-report.md#5-验收与边界`） |
| S30 Crypto | 历史镜像有 16 个精确硬件 driver KAT、逐请求 runtime PM、两轮各 1600 次混合并发及十次重绑。2026-11-19 修复 SHA 请求所有权导致的 Oops 后，VisionFive 2 v1.3B 同负载通过六轮，SHA-256/AES-CBC 共 1,440 对，附加 HMAC-SHA256 KAT 和设备级 runtime PM 恢复通过 | 硬件 timeout 注入/恢复、整机 suspend、安全/性能认证 |
| S31 TRNG | 读取、IRQ、timeout/恢复；四路并发；十次空闲重绑；三次活动 reader 解绑/恢复。2026-11-19 与 QSPI 混合并发，四份 4 KiB 数据完整且哈希各异 | 物理卡死、系统 suspend、熵质量认证；设备移除时活动 read 按 hwrng core 语义允许部分返回/`ENODEV` |
| S33 温度 | 读温、enable/disable、重绑和同镜像重启 | 绝对精度、thermal trip/cooling、过热保护和 suspend |
| S35 AXI DMA/SDMA | AXI 四通道同通道并发 2000/2000、10/10 次 remove/reprobe 及重绑后 200/200 已通过；队列推进和托管注销缺陷已修复。2026-11-19 与 Crypto 混合并发，四通道校验 6,000/6,000、设备级 runtime PM 恢复通过 | SDMA 物理通道 2-7 访问限制；active in-flight abort/remove、硬件错误注入、system suspend；同通道提交的 `non-idle` 错误级日志仍待单独状态机证明 |

## 3. 当前明确阻塞或失败项

1. ~~`STARSIX_CCACHE: DataError` 在启动阶段仍可观察，物理根因未关闭。~~
   **RESOLVED 2026-11-14**：根因为 SPL 在 L2 LIM ECC 初始化前使用 BSS；
   已安装修复版 SPL 的实板结果为冷启动 3/3、同镜像初始加温启动 4/4
   均无四类 CCACHE 错误，最终 production 三路 `ccache_ecc` 计数为 0。
2. RTC warm reboot 的时间增量小于主机单调时钟经过时间，保持
   `FAIL/OPEN`，不能由重新设置时间掩盖。**2026-11-14 当前固件复验**：
   GPIO restart 两轮分别为 RTC `31/22 s`、主机下界 `76.984/80.445 s`；
   U-Boot 只读状态显示 RTC APB/CAL/32K reset 均 assert。临时切换 SBI
   `pm-reset` 后日历无效并被 Linux seed 为 2001，故不存在可接受的
   Linux restart-path 规避；需在最早 firmware/reset owner 修复。
3. ~~CAN DTS 请求 40 MHz、实板驱动获得 39.6 MHz，导致标准 500 kbit/s
   不可用。~~ **RESOLVED 2026-11-12**：Linux 时钟选择修复后，CAN0/CAN1
   标准 500 kbit/s 内部回环各 10/10 通过。
4. SDMA 标称物理通道 2-7 对有效地址的访问限制仍未解释；用户已按
   VisionFive 2 官方参考范围接受 S35，但不能声称八个物理通道全部通过。

## 4. 当前不应重复计入未验证的结果

- S1 最小启动、UART0、四核 SMP 和普通重启已有真实板证据。
- S2 L2 Cache 启动 corrected-data 缺陷已关闭：已安装 SPL 身份为
  `2026.04-rc3-g6ae8290494b3-dirty (Nov 10 2026)`；冷启动 3/3、温启动
  4/4 无 `DataError/DirError/DataFail/DirFail`，最终 production Build ID
  `9d851ad1...` 的三路 `ccache_ecc` 中断计数均为 0。结论只覆盖已测试
  启动与 DMA 消费者范围，不覆盖硬件故障注入和 system suspend。
- S5 I2C、S6 PMIC、S7 MicroSD/MMC1 已完成既定范围验证。
- eth0、eth1 的基础数据路径已通过。
- PCIe0/VL805 USB3 存储路径已有 fresh-artifact 复验。
- UART1-5 均完成独立物理回环限定测试。
- 板载 LED 的实体规律闪烁已由用户确认。
- SPI0 外部 MOSI/MISO 回环已完成限定功能验证。
- CAN0/CAN1 内部回环在真实板上各连续 10 次通过；外部物理层另列。
- 全局 clock/regulator/genpd ignore-unused 收尾已关闭：2026-11-11 分层
  A/B 修复 QSPI clock ownership 并完成无任何 ignore 参数的整机回归；
  2026-11-14 又在当前 production Build ID `d01513ec...` 上 fresh 复验
  unused clock/genpd cleanup、内部数据消费者、Crypto 重绑和 PCIe/USB
  枚举。未连接外设仍按各自阶段保持开放，不由此扩大为功能通过。

## 5. 后续记录规则

1. 每完成一个开放项，在本文件中写入日期、实板工件身份、测试范围和
   原始证据路径；不直接删除历史缺口。
2. `WAIT_HARDWARE` 项在设备到位前保持等待，不用 probe 或官方一致性替代。
3. 限定通过只关闭对应子项，不自动升级为整阶段 `STAGE_PASS`。
4. 每次板测均从 U-Boot 重新加载并核对长度/CRC，记录 live build ID；
   QEMU 或主机构建结果单独标注。
5. 验证通过后清理可再生成的大体积 TFTP 镜像和临时 `O=`，保留源码提交、
   manifest、哈希、原始 UART 和失败样本。

## 6. 关联证据

- 35 阶段计划：`docs/complete-porting-stages.md`
- 2026-11-08 阶段收口：`docs/training/visionsix2-phase-closeout-20261108.md`
- USB3 fresh-artifact 复验：`docs/training/visionsix2-s9-usb3-storage-validation.md`
- CAN 内部回环：`out/bringup/s34-can/board-loopback-20261112/result.md`
- CAN 500 kbit/s 修复：`out/bringup/can-500k-fix/result.md`
- Crypto 混合并发/重绑：`out/bringup/crypto-concurrency-qa/result.md`
- TRNG 并发/重绑/活动 reader 解绑：`out/bringup/trng-concurrency/result.md`
- Watchdog 三次停喂复位：`out/bringup/watchdog-repeat/result.md`
- S35 AXI DMA 队列与生命周期：`out/bringup/dma-lifecycle-qa/result.md`
- S15/全局 clock-reset 当前 production 复验：`out/bringup/s15-clock-reset-final-20261114/result.md`
- S2 CCACHE 冷启动闭环：`out/bringup/ccache-cold-20261114/result.md`
- S17 RTC 当前固件 warm-reboot A/B：`out/bringup/rtc-warm-current-20261114/result.md`
- S19/S31 混合并发及 QSPI runtime PM 恢复：`out/bringup/parallel-pm-20261119/result.md`
- S30/S35 混合并发及 Crypto Oops：`out/bringup/crypto-dma-pm-20261119/result.md`
