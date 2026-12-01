# ZM7110 S1–S35 本轮复验状态

口径：对过去已经有实板验证记录的阶段，本轮必须至少复核一个能代表该阶段的硬件边界；从未完成过验证的阶段，按用户要求标为“跳过”，不把跳过写成通过。QEMU、编译和 `dtc` 结果不替代实板结果。

截至 2026-12-01：35 个阶段已逐项审计；29 个属于本轮复验范围且均已有本轮实板代表性证据；另外 6 个从未验证的阶段按要求跳过。当前为 29 个“通过”、6 个“跳过”、0 个“待补”。

| 阶段 | 本轮处置 | 代表性证据 | 结论与边界 |
| --- | --- | --- | --- |
| S1 | 通过 | SBI（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/sbi-20261129-191110/`）、固定 UART（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/fixed-20261129-230814/`）、Linux clock/reset（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/linux-clock-20261130-072059/`）、restart（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/gpio-restart-20261130-073029/`）、SMP（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/smp-20261130-073137/`） | 五个启动边界均有实板记录 |
| S2 | 通过 | 修复后 provider（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s2-cache-fix-20261130-212123/`） | 隔离补丁工件绑定并注册 3 条 IRQ；原工件失败保留，DMA 一致性不扩张为已验 |
| S3 | 通过 | restart（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/gpio-restart-20261130-073029/`）、四核（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/smp-20261130-073137/`） | restart 与四核在线通过 |
| S4 | 通过 | AON provider（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s4-aon-20261130-202459/`） | AON clock provider 绑定通过，消费者另由后续阶段覆盖 |
| S5 | 通过 | I²C5（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s5-i2c-20261130-223513/i2c5.log`） | DesignWare I²C5 绑定通过 |
| S6 | 通过 | PMIC（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s6-pmic-20261130-223535/pmic.log`） | AXP15060 与两路 regulator 状态、读值通过 |
| S7 | 通过 | MMC（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s7-mmc-20261130-223557/mmc.log`） | 控制器和 `mmc0` 注册通过；当时没有块设备，不宣称介质读写 |
| S8 | 通过 | GMAC0（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s8-dma-reset-20261201-194952/gmac0.log`）、GMAC1（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s8-dma-reset-20261201-194952/gmac1.log`） | 两口各 3/3 ICMP，IRQ 和包计数增长；不包含 PoE 供电 |
| S9 | 通过 | PCIe（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s9-pcie-20261130-212556/provider.log`） | PHY/host 绑定，VL805 以 5.0 GT/s ×1 枚举 |
| S10 | 通过 | 接线后四波特率回环（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s10-uart1-connected-20261201-205952/loopback.log`）、工件身份（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s10-uart1-connected-20261201-205952/identity.txt`）、返回 U-Boot（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s10-uart1-connected-20261201-205952/reboot-catch.log`） | 用户短接 J15 pin11↔pin13 后，`ttyS1` 在 9600、57600、115200、230400 baud 均 TX/RX 256/256 且字节匹配 |
| S11 | 通过 | AON GPIO（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s11-aon-gpio-20261201-072716/aon-gpio.log`） | provider 绑定并注册 4 GPIO |
| S12 | 通过 | LED（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s12-led-20261201-072339/gpio-led.log`） | brightness 写入读回 1/0；未把目视状态算作已验 |
| S13 | 通过 | STG provider（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s13-stg-20261130-212211/provider.log`） | provider、四核 shell、重启通过 |
| S14 | 通过 | ISP provider（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s14-isp-20261130-213303/provider.log`） | PMU 与 ISP clock provider 启动通过；无摄像头输入结论 |
| S15 | 通过 | VOUT provider（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s15-vout-20261130-213328/provider.log`） | PMU 与 VOUT clock provider 启动通过 |
| S16 | 通过 | watchdog（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s16-watchdog-20261201-072743/watchdog.log`）、复位捕获（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s16-watchdog-20261201-072743/reboot-catch.log`） | 停止喂狗后复位回 U-Boot |
| S17 | 通过 | 走时（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s17-rtc-20261201-201209/rtc-tick.log`）、alarm IRQ（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s17-rtc-20261201-201209/rtc-alarm.log`） | 走时增长，5 秒 alarm 令 IRQ 0 → 1，并收到 8 字节 RTC 事件 |
| S18 | 通过 | PL022（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s18-spi-20261130-225411/pl022.log`） | 控制器 ID 和 `spi0` 注册通过；外部环回仍只有旧记录 |
| S19 | 通过 | QSPI 只读（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s19-qspi-20261201-072816/qspi-read.log`） | 16 MiB NOR 两次 4 KiB 样本一致，控制器 IRQ 增长 |
| S20 | 通过 | xHCI（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s20-usb-20261130-212621/provider.log`）、存储检查（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s20-usb-20261130-212621/storage.log`） | xHCI 和 480/5000 Mb/s root hub 通过；当时无 USB 块设备 |
| S21 | 通过 | KMS 前置验证（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/s22-board-dt/pipeline-check.log`） | 纯验证阶段，由 S14/S15 provider 与 S22 pipeline 检查覆盖 |
| S22 | 通过 | KMS（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s22-kms-20261130-222245/display.log`）、fbcon（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s22-fbcon-20261130-222312/display.log`） | 驱动和连接器注册通过；未接显示器，不宣称画面 |
| S23 | 跳过 | [未验证清单](visionsix2-unverified-items-20261112.md) | 从未完成兼容 MIPI DSI 面板验证，按本轮口径跳过 |
| S24 | 通过 | GPU 启动与读回（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s24-pvr-integration-20261130-222800/pvr-vulkan.log`）、五轮 PM（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s24-pvr-integration-20261130-223111/pvr-pm.log`） | 当前提交加隔离接入补丁通过；不是正式生产 DTB 直接结果 |
| S25 | 通过 | PWMDAC（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s25-pwmdac-20261201-074412/pwmdac-playback.log`） | 48 kHz/16-bit/stereo PCM 播放完成；未测模拟波形质量 |
| S26 | 跳过 | [未验证清单](visionsix2-unverified-items-20261112.md) | 从未完成外部 codec 播放/录音验证，按本轮口径跳过 |
| S27 | 跳过 | [未验证清单](visionsix2-unverified-items-20261112.md) | 从未完成 SPDIF 接收端验证，按本轮口径跳过 |
| S28 | 跳过 | [未验证清单](visionsix2-unverified-items-20261112.md) | 从未完成 MIPI CSI 摄像头验证，按本轮口径跳过 |
| S29 | 跳过 | [未验证清单](visionsix2-unverified-items-20261112.md) | 从未完成 ISP 实际图像输入验证，按本轮口径跳过 |
| S30 | 通过 | crypto KAT（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s30-kat-20261130-215207/kat-after.log`） | 16 个硬件驱动 KAT 均 `rc=0`，SDMA IRQ 增长 |
| S31 | 通过 | 取样（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s31-trng-20261201-201255/trng-read.log`）、生命周期（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s31-trng-20261201-201255/trng-lifecycle.log`） | 非零且不同的取样，解绑/重绑后再次读回 |
| S32 | 跳过 | [未验证清单](visionsix2-unverified-items-20261112.md) | 从未用示波器或逻辑分析仪验证 PWM，按本轮口径跳过 |
| S33 | 通过 | 温度（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s33-temp-20261201-201846/temperature.log`）、解绑（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s33-temp-20261201-201846/temp-unbind.log`）、重绑（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s33-temp-20261201-201846/temp-rebind.log`） | 连续读值，解绑后 hwmon 消失，重绑后恢复读值 |
| S34 | 通过 | CAN0（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s34-can-20261201-074337/can0-loopback.log`）、CAN1（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s34-can-20261201-074337/can1-loopback.log`） | 两路 500 kbit/s 硬件内部回环各 10/10；未验外部总线 |
| S35 | 通过 | queue（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s35-queue-20261130-220045/axi-memcpy.log`）、remove/rebind（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s35-remove-20261130-220110/axi-rebound-memcpy.log`）、SDMA（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s35-final-20261130-220136/sdma-memcpy.log`） | AXI DMA 32/32、解绑重绑后 32/32、SDMA 4/4 |

## 收口条件

本轮收口条件已经满足：S10 在 J15 pin11（GPIO42，TX）与 pin13（GPIO43，RX）短接后，冻结的 UART1 RAM 工件四个波特率每轮均出现 `tx=256/256 rx=256/256`，并重启回 U-Boot。本表为 29 个“通过”、6 个“跳过”、0 个“待补”。
