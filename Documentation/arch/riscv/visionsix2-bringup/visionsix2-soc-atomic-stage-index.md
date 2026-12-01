# VisionSix2 ZM7110 原子提交阶段索引

学习时可从 [151 笔 Linux bring-up 逐提交教程](visionsix2-linux-bringup-151-commits.md) 顺着实际历史阅读每笔改动、动机、收益和实板检查点。

记录始于 2026-11-29，证据更新至 2026-12-01。生产学习分支为
`visionsix2-soc-bringup-atomic-20261128`，当前提交为
`42ebbeefea13b94522c087269dfd588ada6dfadb`。该分支包含 151 个提交。
最终 tree 为 `5cc35203d935516d7a5a2c6c9574095968569597`，与重排前备份
`15e83a111bfb` 的 tree 一致。

## 证据等级

| 标记 | 含义 |
| --- | --- |
| 编译通过 | 当前原子提交或检查点已在主机上构建，不能推出实板功能通过 |
| 当前提交旧工件实板记录 | 提交号未变化，已有同一提交生成的旧工件实板日志，本轮重建工件尚未上板 |
| 旧版实板记录 | 另一生产或验证分支已有实板记录，只能作为移植对照 |
| 待现板验证 | 当前原子历史对应工件仍需通过 RAM 加载在 v1.3B 板上验证 |
| 待外设 | 缺少所需外设、连接或人工观察，不能授予功能通过 |
| 当前工件验收失败 | 已运行指定检查，记录实测结果和首个失败边界 |

本轮串口设备为 `/dev/ttyUSB0`。首次上电状态下，2026-11-29 18:44:29 +0800 独占打开后发送
回车，8 秒窗口收到 0 字节。原始文件为
`out/linux-bsp-audit/atomic-checkpoints-20261129/board/prompt-probe.log`。
该次结果不能证明板卡处于 U-Boot，也不能把无输出归因于 Linux。
板卡网口有 1 Gbps carrier，但 `192.168.77.2` 没有 ARP 或 ICMP 响应。J-Link
报告 3.309 V target voltage，scan chain ID 与配置不符，U74 target examination
失败，状态为 unknown。只读 attach 日志位于同目录的 `openocd-targets.log`。

## 首启与 UART0 检查点

| 边界 | 提交 | 当前构建 | 配置闭包 | 实板状态 |
| --- | --- | --- | --- | --- |
| SBI 单核首启 | `5c11d3eb63f9` | Image 1,207,380 字节，SHA-256 `2cc4deaf51f9f42e0815917ec71a439047727413facd1e9cea23e861028c3162`，CRC32 `f51599f1`。first-light DTB 840 字节，SHA-256 `bd8492cf9a4047b2c5d1697005fdf32d7f5a16564c212bc9a32a2dbaada28804`，CRC32 `c49e013e` | `SERIAL_EARLYCON_RISCV_SBI=y`，SMP 关闭 | 当前提交和当前工件实板通过。Linux 在 0.158370 秒输出 `VISIONSIX2_INIT_REACHED` |
| 固定时钟 UART0 | `4f9a51335dc4` | Image 1,274,588 字节，SHA-256 `0ea46a435e4e7f9e75053080a33e246eb8cbf9650b474fd94032adb8763e567f`，CRC32 `c9a2b34b`。板级 DTB 1,856 字节，SHA-256 `6b11b196dae43f77ee047a39a0e12e621de9d37b415ae2cc60c60831a2b41662`，CRC32 `ed191210` | `SERIAL_8250_CONSOLE=y`、`SERIAL_8250_DW=y`，SMP 关闭 | 旧实板工件注册 `ttyS0` 并回显 `ATOMIC_FIXED_4f9a51335dc4`。旧身份文件完整 SHA 有误，来源按下文重建复核 |
| Linux 接管 UART0 clock/reset | `61e900a72531` | Image 1,308,316 字节，SHA-256 `c7b4047cf2254c20cb5014144671b4771bff8d995f8a49d1fa3d6fdc999d562a`，CRC32 `418c8b84`。板级 DTB 3,755 字节，SHA-256 `37c87b952fe772df4b080837383f303bcad8bd6adc5853778ab3e7b50950d262`，CRC32 `2e8d1401` | PLL、SYSCRG、reset、DW UART 均为内建，SMP 关闭 | 当前提交和当前工件实板通过。early console 连续切换到 `ttyS0`，并回显唯一标记 `ATOMIC_LINUX_CLOCK_61e900a72531` |
| GPIO restart | `2b82451f74d7` | Image 1,342,300 字节，SHA-256 `801d9712a0a504884441acd598607b060dc5c0f89b4928ecd4153e2c8589aa66`，CRC32 `d3c03fe0`。板级 DTB 4,114 字节，SHA-256 `8e92de9939dcb5b1a2693611c529c43763b9398d8fe3be56d4676dbc130bd276`，CRC32 `8ac059ee` | system GPIO 与 restart consumer 已接入，SMP 关闭 | 当前提交和当前工件实板通过。普通 reboot 经 SPL、OpenSBI 返回 U-Boot |
| 四核 SMP | `95995784a64b` | Image 1,469,788 字节，SHA-256 `75b9c65f2419dd39f0f7d238c8210e8c6f10d258528b90e4d4c50e088ed3862d`，CRC32 `712d9ca9`。板级 DTB 5,122 字节，SHA-256 `e76295c984fea41fe8b2b4b97f58d85e6185f6d69bcc73ef05a0d461e9874e23`，CRC32 `b966ec96` | hart 1–4、`CONFIG_SMP=y`、`CONFIG_NR_CPUS=4`，保留 GPIO restart | 当前提交和当前工件实板通过。Linux 带起 4 CPU，online 为 `0-3`，UART0 双向可用并正常 reboot |

三个 fresh 构建目录位于
`out/linux-bsp-audit/atomic-checkpoints-20261129/`。对应 vmlinux Build ID 分别为
`3a29504251f1301291d322dbe9f15fb965b0d777`、
`1164229f14e6076df11cc33be16cca3f680f511a` 和
`46c4c01dc07c7c3b411d1bfa0a93ab5c48d34f82`。GPIO restart 与四核 SMP
检查点的 vmlinux Build ID 分别为
`30c41da9f860ce5acd1e7700f8f3bc07ee42f6d4` 和
`cee5a364b36e86571d2de5a9a58148f9f9c485fa`。

板测沿用现有 U-Boot、OpenSBI、TFTP 根 `out/` 和 RAM 地址。建议启动参数为
`console=ttyS0,115200 earlycon=sbi keep_bootcon loglevel=7`。首个检查点只使用
`earlycon=sbi keep_bootcon loglevel=7 printk.devkmsg=on`，配套
`out/bringup/visionsix2-s1-split/first-light.cpio`，CRC32 为 `060e6e5f`。
两个 UART0 检查点共同使用可回显输入的
`out/bringup/s1/initramfs.cpio`，CRC32 为 `1b61c6d7`。每次启动前重新 TFTP
Image、DTB 和对应 initramfs，并在板端核对长度和 CRC32。

## 时钟依赖审核

| 依赖链 | 原子提交顺序 | 主机证据 | 实板证据 |
| --- | --- | --- | --- |
| S4 AON | binding `afa21ff34400` → provider `94e2cc95a3f1` → node `6166c02b6e98` → 板级频率 `54a871af40f3` → config `cb712506c08a` | `54a871af40f3` 同时提供 RTC 32,768 Hz、GMAC0 RGMII 125 MHz、GMAC0 RMII 50 MHz。已核对最终 DTB 的频率与父引用 | 当前 `cb712506c08a` 实板确认 provider 成功绑定。RTC/GMAC 功能仍待当前 consumer 工件验证 |
| S13 → S9 → S20 | STG binding/provider 在 `f79215dc9fff`、`38418548f2c4`，节点与配置在 `047777c1f931`、`f1f61d0fd573`。PCIe PHY/host 在 `4273b413e017` 到 `e8be6bd0d6d7`。VL805/xHCI 在 `21c9ba465086`，生命周期修复在 `ffb19f6dbc09` | 53 组历史 DT 输入通过，三个阶段工件独立构建 | 当前 STG 绑定、VL805 枚举及 xHCI 根集线器通过。USB 块设备读回和生命周期对照待测 |
| S14 ISP | 共享 PMU `701c250f8cfb` → ISP provider `33ea56a5e2a1`、`0357efa15607` → PMU node `1f079dddc6c9` → DVP 定义与 74.25 MHz `70ba0f85fe48`、`b255019084bc` → domain `295b68e299dc` → config → PM 修复 `705d28dbdb06` | 阶段末端 DTB 含 `dvp_clk = 74250000`。历史 DT 输入通过 | provider 级验证仅有旧版记录。摄像头输入待外设 |
| S15 VOUT | VOUT provider `6adf313ceed2`、`0c7f3b373177` → HDMI pixel 定义与 297 MHz `2cef37fd0a8c`、`523c9462ef10` → domain `65d0e1b9569a` → config → PM 修复 `f31f1a798de9` | 阶段末端 DTB 含 `hdmitx0_pixelclk = 297000000`。共享 PMU 只引入一次 | 旧版 `09a99403f709` 有生产和诊断启动记录。显示输出由 S22 单独验收 |

逐版本检查记录位于
`out/linux-bsp-audit/soc-atomic-integrated-20261129/history-dtc.log`。本轮结果为
151 个提交、53 组连续不同的 DT 输入全部通过。

## 按功能边界安排验证

- 把同一功能的 binding、驱动、DTS 和 defconfig 作为一组，通常 2–5 笔。在第一个能实际使用该功能的提交做完整 `Image + DTB` 构建和实板测试。检查生成的 `.config`、`vmlinux` 符号和最终 DTB，确认板上会运行预期驱动。
- 时钟、复位、电源域和 DMA 等 provider 在第一个 consumer 启用前保留独立检查点。首次启用 consumer 时，再测实际数据或用户可观察的结果。各轮复用 UART0 双向和四核在线作为基本回归。
- 能单独复现的修复在修复前后执行同一项测试。验收失败时，保留首个失败日志与最后正常工件，暂停依赖该功能的后续验收。独立功能可继续验证。阶段合入后的整合镜像再跑一遍已覆盖功能的冒烟回归。
- 每条记录保存阶段、提交范围及检查点完整 SHA、配置与工件 SHA-256、RAM 加载长度与 CRC32、板卡修订和外设、bootargs、实际命令、预期和观测、PASS/FAIL/待验证及原始日志路径。主机、QEMU、实板和旧版结果分别记账。

| 检查点 | 实板通过条件 | 当前证据与待办 |
| --- | --- | --- |
| SBI → 固定 UART0 → Linux clock/reset UART0 → GPIO restart → SMP | 早期日志、双向回显、重启链、4 核 online | 五个检查点见上文 |
| S2 `1e66da1a1127` | 缓存驱动绑定，预期 3 个 `ccache_ecc` 中断注册。DMA 一致性随实际 DMA consumer 做数据校验 | 原提交实板失败（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s2-cache-20261130-202307/provider.log`）。原历史到 `92b3df7cced0` 才启用依赖。以同一提交加 单行配置补丁（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/s2-cache-fix/source.patch`） 重建后，驱动绑定及 IRQ 1、3、2 注册通过（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s2-cache-fix-20261130-212123/provider.log`） |
| S4 `cb712506c08a` | AONCRG 绑定，DTB 三路父引用及频率正确。RTC/GMAC 功能在各自 consumer 阶段验收 | Provider 绑定实板通过。见下文及 板测日志（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s4-aon-20261130-202459/provider.log`） |
| S5/S6/S7 `385d49f84237`、`612a7f841aa2`、`ffb7e7373e89` | I²C adapter、PMIC 驱动及电源轨、SD 控制器和实际只读数据 | I²C5、PMIC 与 SD 控制器当前工件均绑定成功，PMIC 确认两路电源轨。S5 原 DTB 无 EEPROM consumer，S7 未枚举 SD 块设备 |
| S8 `c463f79f494d` 及随后各修复 | 双口分别协商并传输数据。对 RGMII、PHY clock 和 DMA reset 修复分别保留原失败场景和结果 | 四个原提交均实板运行。阶段末端双线复测通过，GMAC0 为 100 Mbit/s 全双工，GMAC1 为 1 Gbit/s 全双工，两口分别完成 3/3 个 ICMP 应答 |
| S13 → S9 → S20 `f1f61d0fd573`、`e8be6bd0d6d7`、`21c9ba465086` / `ffb19f6dbc09` | 依次确认 STG provider 绑定、PCIe 枚举 VL805、xHCI 注册和 USB 存储只读校验。生命周期修复需独立验证解绑重绑 | 前三个观察点通过。未枚举 USB 块设备，识别到外接 hub 和 `usb2-port2` 过流提示。见下文 |
| S14/S15 `bf8513e56a55` → `705d28dbdb06` → `f31f1a798de9` | PMU 和时钟域绑定，核对 DVP 74.25 MHz、HDMI pixel 297 MHz。PM 修复前后对照 probe 和运行时状态 | 三轮绑定均通过，两个 clock controller 在取样时都为 `active`。未触发 PM 错误路径，摄像与显示消费者另测 |
| S35 `02728867a880`、`6b3d4270cd54`、`da05a8ff212d` 与 S30 `eaa404ed3335` | AXI 连续排队传输数据一致，解绑重绑后重复传输，SDMA 实际搬运，crypto 硬件 KAT 及并发 hash | AXI 队列和卸载都已独立复现修复前失败、修复后通过。SDMA 复制 4/4、KAT 16/16 通过。并发 hash 待测 |
| S22 `1135c3adfd23`、`ac6ec33fa9f0`、`81eac9eb6117`、`2d11b6e711cc`、`dc74c12c11dc` | DC8200 与 HDMI 分别编译，核对板级 endpoints 和 supplies，实板连接器、模式、扫描画面及 VT 交互 | 前三点主机通过，两份生产工件均已实板绑定并注册 `card0-HDMI-A-1`。fbcon 工件探测为 `disconnected`、EDID 0 字节，无 `fb0`，画面与 VT 待接屏 |
| S24 `1038752d5245` | 单独启用 `CONFIG_DRM_POWERVR`，验证固件启动与实际 GPU 读回 | 配置版编译通过，原 DTB 缺 GPU 节点。隔离工件补入板级节点、XPbmtUC 和 BXE 依赖后，固件启动和 Vulkan 4 KiB 回读实板通过 |

## S1–S35 对照表

本轮按“已有历史验证则复验、从未验证则允许跳过”的统一口径汇总在 [S1–S35 本轮复验状态](visionsix2-35-stage-revalidation-20261201.md)。35 个阶段均已逐项归类并收口：29 个通过、6 个按要求跳过、0 个待补。

| 阶段 | 当前生产提交 | 主要依赖与紧随修复 | 验证提交或证据 | 当前结论 |
| --- | --- | --- | --- | --- |
| S1 | `5c11d3eb63f9..95995784a64b` | SBI 可观察性 → 固定 UART0 → Linux clock/reset → restart → SMP | 本文首启表、`visionsix2-commit-boundary-audit.md` | 五个边界均有实板通过记录，其中固定 UART0 的旧身份已重建复核 |
| S2 | `5dda20f48910..1e66da1a1127` | S1。中断修复 `1e66da1a1127`，补丁提前启用 `CACHEMAINT_FOR_DMA` | 本文验收表。旧版候选 `77913d350e20` | 原工件失败，补丁工件的驱动绑定及三条 IRQ 注册通过。实际 DMA 一致性待测 |
| S3 | `979176267283..95995784a64b` | system GPIO、restart、四核 | 本文首启表、`visionsix2-s3-final-acceptance.md` | 当前原子工件已验证 restart 与四核；其余 S3 provider 仍按旧版记录区分 |
| S4 | `afa21ff34400..cb712506c08a` | SYSCRG 提供 `stg_axiahb`、`apb_bus`、`gmac0_gtxclk`。板级三路频率在 `54a871af40f3` | 本文验收表。旧版 `visionsix2-s4-final-acceptance.md` | 当前 provider 绑定实板通过。消费者功能待当前工件复验 |
| S5 | `da6ef8937acb..385d49f84237` | S4 AON 与 pinctrl | I²C5 实板记录（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s5-i2c-20261130-223513/i2c5.log`） | I²C5 绑定 DesignWare，现场逻辑编号 `i2c-0`。原 DTB 无 EEPROM consumer |
| S6 | `da8cfc342b27..612a7f841aa2` | S5 I2C5 | PMIC 实板记录（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s6-pmic-20261130-223535/pmic.log`） | AXP15060 在 `0-0036` 绑定，`vcc_3v3` 和 `vdd-cpu` 读回为 3300000、900000 µV，均 enabled |
| S7 | `3738ea19e885..ffb7e7373e89` | S6 regulator；SD 实际数据检查需介质及 DMA 配置核对 | MMC 实板记录（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s7-mmc-20261130-223557/mmc.log`） | SD 控制器绑定、注册 `mmc0`，ext4 可用；未枚举 SD 块设备，实际数据待读 |
| S8 | `71fa69adf0b5..73709e8ad95d` | S4 AON。RGMII timing、PHY clock、DMA reset 三笔修复紧随。DMA reset 回调也作用于共用驱动的 ZM7100，待目标验证 | 启用后失败（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s8-enable-20261201-073900/gmac1.log`）、RGMII 对照（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s8-timing-20261201-073958/gmac1.log`）、PHY 时钟（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s8-phy-clock-20261201-074053/gmac1.log`）、双线末端 GMAC0（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s8-dma-reset-20261201-194952/gmac0.log`）、双线末端 GMAC1（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s8-dma-reset-20261201-194952/gmac1.log`） | GMAC1 从 RGMII 修复开始连续三个生产工件各 3/3。阶段末端接入两根线后，GMAC0 经路由器局域网完成 3/3，RX IRQ 2 → 8；GMAC1 直连主机完成 3/3，RX IRQ 0 → 4。两口统计均无 RX/TX/CRC 错误。并发、长流量、PHY clock 独立失效条件与 ZM7100 回归待验；当前网线不支持 PoE，本阶段不验 PoE 供电 |
| S9 | `4273b413e017..e8be6bd0d6d7` | S13 STG | 当前实板日志（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s9-pcie-20261130-212556/provider.log`） | PCIe PHY/host 绑定，VL805 `1106:3483` 枚举，链路 5.0 GT/s ×1 |
| S10 | 无 | 额外 UART 属验证分支，不进入当前生产树 | `visionsix2-isolated-s10-uart`，提交 `a7a8837287a8`；接线后 UART1 回环（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s10-uart1-connected-20261201-205952/loopback.log`） | 用户短接 GPIO42↔GPIO43 后，`ttyS1` 在 9600、57600、115200、230400 baud 均完成 TX/RX 256/256、字节匹配，重启返回 U-Boot |
| S11 | `6715a2e9c708..c82517dc28a2` | S4 AON | 当前 GPIO provider（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s11-aon-gpio-20261201-072716/aon-gpio.log`） | `17020000.pinctrl` 绑定并注册 4 个 GPIO，内核 GPIO 字符设备与 sysfs ABI 均关闭 |
| S12 | `6c35e48ef55d..c55da85512c9` | S11 AON GPIO | 亮度读回（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s12-led-20261201-072339/gpio-led.log`）、当前配置（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/s12-led/.config`） | 当前工件亮度值写入后分别读到 1 和 0。生成配置关闭 `LEDS_TRIGGERS`，触发器和目视验证待验 |
| S13 | `f79215dc9fff..f1f61d0fd573` | S1 SYSCRG | 当前工件实板日志（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s13-stg-20261130-212211/provider.log`） | 当前 provider 绑定通过，四核 shell 正常并可重启回 U-Boot |
| S14 | `701c250f8cfb`、`33ea56a5e2a1`、`0357efa15607`、`1f079dddc6c9`、`70ba0f85fe48`、`b255019084bc`、`295b68e299dc`、`39e515b437ef`、`037e9c76d4c0`、`705d28dbdb06` | S4/S13。共享 PMU 仅一笔，PM 修复紧随 | 修复前（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/media-pre-20261130-213237/provider.log`）、ISP 修复后（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s14-isp-20261130-213303/provider.log`） | PMU 与 ISP 正常启动实板通过。PM 错误路径待测，ISP 输入待外设 |
| S15 | `6adf313ceed2`、`0c7f3b373177`、`2cef37fd0a8c`、`523c9462ef10`、`65d0e1b9569a`、`bf8513e56a55`、`f31f1a798de9` | S14 共享 PMU | VOUT 修复后（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s15-vout-20261130-213328/provider.log`） | VOUT 正常启动实板通过。PM 错误路径与 HDMI 消费者待测 |
| S16 | `2f88d08e494f..2783187ebadc` | S1 clock/reset | 看门狗启用（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s16-watchdog-20261201-072743/watchdog.log`）、复位日志（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s16-watchdog-20261201-072743/reboot-catch.log`） | 原提交在 6 秒超时停止喂狗后复位，捕获 SPL、OpenSBI 和 U-Boot |
| S17 | `8481a85eaba1..46889728f3d7` | S4 RTC clock | 当前 RTC 走时（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s17-rtc-20261201-201209/rtc-tick.log`）、当前闹钟 IRQ（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s17-rtc-20261201-201209/rtc-alarm.log`） | 原提交 `rtc0` 两次读取相差 2 秒；设置当前时间后 5 秒的闹钟，`/dev/rtc0` 返回 8 字节事件，`rtc_starsix` IRQ 0 → 1。掉电保持待验 |
| S18 | `a16bcf78d8e8..8b0f6dbbc8ae` | S1 pinctrl/reset | 当前 PL022 日志（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s18-spi-20261130-225411/pl022.log`）、`out/bringup/isolated-stages-v2/S18/` | 当前原提交绑定 PL022，ID `00041022`，注册 `spi0`，重启返回 U-Boot。外部环回仅有旧版记录 |
| S19 | `3c20d5bce71a..cce091db6e28` | S13 STG。named clocks、remove/reprobe、ZM7110 作用域修复紧随 | 当前 NOR 只读日志（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s19-qspi-20261201-072816/qspi-read.log`）、RAM 工件身份（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s19-qspi-20261201-072816/identity.txt`）、看门狗退出（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s19-qspi-20261201-072816/reboot-catch.log`） | 原提交验证 16 MiB NOR，两轮各取两次 4 KiB 样本，哈希一致。两轮 IRQ 分别从 6 增至 924 和 46。末轮看门狗返回 U-Boot。逐笔生命周期、解绑重绑和写入待验 |
| S20 | `21c9ba465086..ffb19f6dbc09` | S13 → S9。runtime PM 验收需另用 `CONFIG_PM=y` 的成对构建 | xHCI 实板日志（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s20-usb-20261130-212621/provider.log`）、存储检查（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s20-usb-20261130-212621/storage.log`） | 当前修复后工件的 xHCI、USB 480/5000 Mb/s 根集线器通过。未发现块设备，前后对照和解绑重绑待测 |
| S21 | 无 | S14/S15 为显示前置 provider | `visionsix2-s21-s22-hdmi-debug-report.md` | 纯验证阶段 |
| S22 | `1135c3adfd23..dc74c12c11dc` | S14/S15、S6 HDMI supplies。核心 → 辅助模块 → HDMI → 板级连接 → KMS → fbcon | 板级 DT 核对（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/s22-board-dt/pipeline-check.log`）、KMS（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s22-kms-20261130-222245/display.log`）、fbcon（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s22-fbcon-20261130-222312/display.log`） | 内核驱动绑定及连接器注册通过。当前未探测到显示器，模式、画面与 fbcon 交互待接屏 |
| S23 MIPI DSI | 无 | VOUT、已识别的兼容面板与供电 | [外设待验证清单](visionsix2-unverified-items-20261112.md) | 待兼容屏，缺面板时序、连续画面和恢复证据 |
| S24 | `1038752d5245` 为独立 GPU 电源生命周期提交 | S14 共享 PMU。原提交 DTB 缺 GPU 节点，板测另加隔离支持补丁及固件 | 配置构建（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/s24-pvr-config/probe-preflight.log`）、隔离补丁（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/s24-pvr-integration/source.patch`）、启动（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s24-pvr-integration-20261130-222800/boot.log`）、读回（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s24-pvr-integration-20261130-222800/pvr-vulkan.log`）、五轮 PM（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s24-pvr-integration-20261130-223111/pvr-pm.log`） | 当前提交加隔离补丁的工件通过固件启动、两次 4 KiB 回读、五次挂起和恢复后的 GPU ID 查询。首次读回 GPU IRQ 82 从 0 到 112。正式历史中的 GPU 板级接入仍待整理 |
| S25 | `f0fc3da2c8ab..42ebbeefea13` | S35 DMA、S14 PMU | 最终生产 Image/DTB 校验（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/s25-pwmdac/SHA256SUMS`）、PCM 播放（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s25-pwmdac-20261201-074412/pwmdac-playback.log`） | 最终生产工件注册 PWMDAC 声卡，`aplay --fatal-errors` 完成 48 kHz、16 位立体声样本，返回 0 并关闭 PCM。启动和停止各有一条 AXI DMA `apb_regs not initialized`，模拟输出质量与长时间播放仍待测 |
| S26 Codec/声卡 | 无 | 已识别的 codec、供电和时钟 | [外设待验证清单](visionsix2-unverified-items-20261112.md) | 待 codec 型号及播放、录音、音量验证 |
| S27 SPDIF | 无 | 接收器或逻辑分析仪 | [外设待验证清单](visionsix2-unverified-items-20261112.md) | 待输出格式与连续性验证 |
| S28 MIPI CSI | 无 | 兼容摄像头、I²C、供电与时钟 | [外设待验证清单](visionsix2-unverified-items-20261112.md) | 待传感器身份、格式及连续帧验证 |
| S29 ISP | 无 | S14 ISP 时钟和 S28 CSI 实际输入 | [外设待验证清单](visionsix2-unverified-items-20261112.md) | 待图像处理、连续帧及恢复验证 |
| S30 | `4dabcbd69281..eaa404ed3335` | S35 secure DMA。runtime PM 与每请求 hash state 修复紧随 | 当前工件硬件驱动 KAT（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s30-kat-20261130-215207/kat-after.log`） | 隔离 fixture 点名测试 16 个驱动，均 `rc=0`，SDMA PLIC 29 从 0 增至 1322。并发 hash 和 PM 故障路径待测 |
| S31 | `fd471cdbed11..e9cbcb10d9cf` | S13 STG。注册失败清理 `61e0c8175825` | 当前 TRNG 取样（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s31-trng-20261201-201255/trng-read.log`）、解绑重绑（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s31-trng-20261201-201255/trng-lifecycle.log`） | 硬件驱动为当前 `hwrng` provider，两个 64 字节样本均非零且彼此不同；解绑后 provider 消失，重绑后再次读取 64 字节成功。熵评估与注册失败路径待验 |
| S32 PWM | 无 | 示波器或逻辑分析仪 | [外设待验证清单](visionsix2-unverified-items-20261112.md) | 待频率、占空比和禁用后电平验证 |
| S33 | `4c4849925398..f6277d03efa2` | S13 STG | 当前温度取样（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s33-temp-20261201-201846/temperature.log`）、解绑（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s33-temp-20261201-201846/temp-unbind.log`）、重绑读回（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s33-temp-20261201-201846/temp-rebind.log`） | `zm7110_temp` 绑定并连续读取；解绑后 hwmon 消失，重绑后以 26511 m°C 恢复读回。绝对温度校准待验 |
| S34 | `99346525dff8..6376cf55ee8a` | S1 clock/reset/pinctrl | CAN0（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s34-can-20261201-074337/can0-loopback.log`）、CAN1（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s34-can-20261201-074337/can1-loopback.log`） | 原提交两路各 10/10 帧通过 500 kbit/s 硬件内部环回，SocketCAN 软件环回关闭。外部收发、ACK、总线恢复和 CAN FD 待验 |
| S35 | `b5f5027e8269..da05a8ff212d` | S13 STG。AXI queue、remove ownership、ZM7110 作用域修复分别保留 | 队列旧版复现（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s35-pre-20261130-220926/axi-failure-detail.log`）、队列修复（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s35-queue-20261130-220045/axi-memcpy.log`）、旧卸载失败（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s35-queue-20261130-220229/axi-rebind.log`）、卸载修复后再复制（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s35-remove-20261130-220110/axi-rebound-memcpy.log`）、末端 SDMA（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s35-final-20261130-220136/sdma-memcpy.log`） | 队列修复前 7/32 与复核 6/32 失败，修复后 32/32 通过。修复前重绑报 `-EEXIST`，修复后重绑及 32/32 通过。末端 SDMA 一条逻辑通道 4/4 通过，物理 bank 2–7 仍报告地址拒绝 |

## 其他本地分支的独有改动

先前对 59 个本地分支的祖先与用途归类见 [提交边界审核](visionsix2-commit-boundary-audit.md)。本轮按当前生产末端复核了以下差异。

| 分支 | 独有改动及处置 |
| --- | --- |
| `visionsix2-isolated-s10-uart` | `a7a8837287a8` 含逐 UART 测试 DTS 和静态环回工具，索引将其作为验证分支证据 |
| `visionsix2-isolated-s19-readguard` | `3ed8b8b0e61f` 的 NOR 操作白名单留在隔离夹具。独立修复 `db98ce5bcca9` 移植到 `visionsix2-s19-spi-nor-debugfs-fix-20261201` 的 `59fc1a0efb9c`，补全 `SWAP16` 名称并按数组元素数限制索引。开启 DEBUG_FS 后实板读取 `gd25lq128d` 参数、flags 及两次 4 KiB 样本，通过。该 NOR 未报告 `SWAP16`。驱动参数（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s19-spi-nor-debugfs-fix-20261201-074524/spi-nor-debugfs.log`） |
| `visionsix2-isolated-s31-fixture-reg` | `ea23fefba0b5` 让超时注入夹具附带的诊断从锁保护接口读取状态。生产链没有该夹具开关 |
| `visionsix2-isolated-s35-lifecycle` | `6b113a95b2e8` 调整 SDMA 时钟顺序。当前生产 DTS 已有相同的 `apb_pclk` 和 `ahb` 角色 |

PL022 的 AMBA reset 处理自 `6df9f5d1fbb7` 起按 ZM7110 机器限定。
Cadence QSPI、PL08x 与 AXI DMA 的作用域修正分别保留在
`70067c821bca`、`311a36ca4519`、`da05a8ff212d`，阶段末端再验收。
Crypto 从引入起使用独立的 `starsix,zm7110-crypto` 匹配项。
保留这些历史提交 SHA 供已完成的板测对照。

## 逐提交证据台账

[151 笔提交台账](commit-validation.tsv) 按生产 Git 顺序列出每笔
提交所用的 DT 输入检查、原配置构建、验证构建、原配置 RAM 记录、
测试配置 RAM 记录和源码补丁 RAM 记录。固定时钟 UART0 的旧身份复核单列。
RAM 记录要求 Image、DTB、initramfs 均有长度与 CRC；功能结论以该阶段
的串口探针和上表为准，失败记录同样纳入台账。

截至 2026-12-01，151 笔全部覆盖 DT 输入检查，32 笔有独立原配置
Image/DTB 构建。31 笔有完整身份的原配置 RAM 实板记录。5 笔有测试配置记录，
3 笔有源码补丁记录，1 笔为固定 UART0 的旧身份复核。各列有重叠。
合计 38 笔有上述任一类 RAM 记录，113 笔尚无。同一阶段的其他提交由检查点覆盖其组合效果，
故障修复有条件时保留同一场景的前后记录。

S8 使用 独立计时夹具（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/gmac-test-fixture.sha256`），串口记录确认
原配置 `setitimer` 返回 `ENOSYS`。每次独立启动一次单包 Ping，
以单调时钟限制等待时间。四个原配置均关闭 `CACHEMAINT_FOR_DMA`，
末端提交只调整这组缓存配置后同样完成 3 次应答。该对照覆盖千兆下的短 ICMP，
长流量和双口场景仍待测试。配置差异（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/s8-dma-cache-config/config-delta.log`）

双线复测使用 更新后的夹具（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/gmac-test-fixture-dual.sha256`）。
GMAC0 临时使用 `192.168.1.250/24` 并访问路由器局域网网关
`192.168.1.1`；GMAC1 使用 `192.168.77.2/24` 访问主机
`192.168.77.1`。测试前 `192.168.1.250` 无应答，测试后两个
接口均由脚本清理地址并关闭。用户确认当前网线不支持 PoE，因此本轮结果只证明
GMAC0 的 100 Mbit/s 数据链路，不包含 PoE 电气供电验证。

Linux warm reboot 返回 U-Boot 后，多轮首次 TFTP 在
`EQOS_DMA_MODE_SWR stuck` 处失败。由 U-Boot 自己执行 `reset` 后
重新截停，随后 GMAC1 TFTP 恢复。此记录用于区分固件的启动传输边界和
Linux 侧收发边界。S8 暖重启恢复（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/recovery-s8-timing-20261201.log`）

## 当前实板执行顺序

单检查点执行器为
`out/linux-bsp-audit/atomic-checkpoints-20261129/run-board-checkpoint.sh`。它在任何
TFTP 或 `booti` 前先校验主机 SHA-256 并要求串口出现 `StarFive #`。
`sbi` 正式运行记录位于
`out/linux-bsp-audit/atomic-checkpoints-20261129/board/sbi-20261129-191110/`。
U-Boot 为 2021.10，DRAM 为 `0x40000000..0x13fffffff`，固件保留区为
`0x40000000..0x4005ffff`。Image、DTB、initramfs 的 TFTP 长度与 CRC32
全部匹配，Linux first light 通过。marker 后固件 reboot 未返回 U-Boot，下一检查点
需要重新上电。

`fixed` 正式运行记录位于
`out/linux-bsp-audit/atomic-checkpoints-20261129/board/fixed-20261129-230814/`。
三份载荷 CRC32 为 `c9a2b34b`、`ed191210`、`1b61c6d7`。
Linux 在 `0x10000000` 注册 `ttyS0`，IRQ 1，base baud 1,500,000，并从
SBI 输出切换到 16550A console。PID 1 接收并返回
`ATOMIC_FIXED_4f9a51335dc4`，证明 UART0 双向传输。
旧身份文件误写完整 SHA `4f9a51335dc4e4d568c472bf11bfc32345921f0f`。
构建工作树对应 Git 提交 `4f9a51335dc46f9514954f4e50f702d315202aa0`。
从该工作树独立重建，`.config`、DTB、`System.map` 逐字节相同，
Image 的 26 个不同字节对应内建默认 cpio 的时间戳与 ELF build ID。
旧身份文件保留原样。重建比对（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/fixed-clock-uart0-reproduction/provenance-comparison.log`）

`linux-clock` 正式运行记录位于
`out/linux-bsp-audit/atomic-checkpoints-20261129/board/linux-clock-20261130-072059/`。
三份载荷 CRC32 为 `418c8b84`、`2e8d1401`、`1b61c6d7`。
PLL、SYSCRG、reset 和 DW UART 内建的单核 Linux 保持 SBI early console 输出，随后在
`0x10000000` 注册 IRQ 1、base baud 1,500,000 的 16550A `ttyS0`，console 从
disabled 切换到 enabled。PID 1 接收并返回
`ATOMIC_LINUX_CLOCK_61e900a72531`，首个强制实板关口通过。

`gpio-restart` 正式运行记录位于
`out/linux-bsp-audit/atomic-checkpoints-20261129/board/gpio-restart-20261130-073029/`。
三份载荷 CRC32 为 `d3c03fe0`、`8ac059ee`、`871507f3`。单核 Linux
进入 BusyBox shell并返回 `ATOMIC_GPIO_RESTART_2b82451f74d7`；普通 reboot
输出 `reboot: Restarting system`，约 6.4 秒后捕获到 SPL、OpenSBI、U-Boot
2021.10 和 `StarFive #`。

`smp` 正式运行记录位于
`out/linux-bsp-audit/atomic-checkpoints-20261129/board/smp-20261130-073137/`。
三份载荷 CRC32 为 `712d9ca9`、`b966ec96`、`871507f3`。Linux 报告
`smp: Brought up 1 node, 4 CPUs`，sysfs online 为 `0-3`，UART0 返回
`ATOMIC_SMP_95995784a64b`；普通 reboot 再次约 6.4 秒返回 U-Boot。

S2 与 S4 使用 `visionsix2_min_defconfig` 独立构建，日志分别保存在
`s2-cache-20261130-202307`（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s2-cache-20261130-202307/identity.txt`）
与 `s4-aon-20261130-202459`（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s4-aon-20261130-202459/identity.txt`）。
Image、DTB、initramfs 的板端 CRC 分别为 S2 `8d8988ae` / `3f775507` / `871507f3`，
S4 `6b1574cd` / `fd3d3dce` / `871507f3`。完整 SHA-256 在各自构建目录的
`s2-cache/SHA256SUMS`（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/s2-cache/SHA256SUMS`）
和 `s4-aon/SHA256SUMS`（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/s4-aon/SHA256SUMS`）。
两轮均以 `console=ttyS0,115200 earlycon=sbi keep_bootcon loglevel=7 printk.devkmsg=on` 加各自
`atomic_checkpoint` 标签从 RAM 启动，最终普通 reboot 返回 U-Boot。
S2 的 DTB 中断描述为 `1 3 4 2`，中断父节点为 PLIC。实板未出现 `ccache_ecc`，构建配置和
`System.map` 也确认没有链接缓存驱动。S4 的 `17000000.clock-controller` 成功绑定到
`clk-starsix-zm7110-aon`，三路频率是从 DTB 解码出的配置值。

1. 先取得现有 U-Boot `StarFive #` 提示符，保存 `version`、`bdinfo`、
   `printenv ipaddr serverip`。
2. SBI 首启使用专用 marker initramfs。两个 UART0 检查点使用同一回显
   initramfs 和相同 RAM 地址。每次 fresh TFTP，核对本页 CRC32 后启动。
3. 在固定时钟和 Linux clock/reset 两轮分别执行
   `printf 'ATOMIC_UART_<commit>\n'`，保存命令回显和返回标记。
4. 固定时钟通过而 Linux clock/reset 失败时，只在
   `4f9a51335dc4..61e900a72531` 间定位，先核对实际 DTB、`baudclk`、
   `apb_pclk`、两条 reset 与 console 切换日志。
5. UART0 接管通过后再测 GPIO restart 和四核，随后按
   S13 → S9 → S20、S14/S15、S22、S35/S30 的依赖顺序推进。

所有当前板测结果必须记录提交号、Image/DTB SHA-256 与 CRC32、bootargs、原始串口
日志和结论。没有当前原子工件的板端身份匹配时，只保留为旧版实板记录。
