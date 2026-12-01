# 从 SBI 首启到板载外设：VisionSix2 的 151 笔 Linux bring-up 提交

本分支保留 151 笔移植提交，并在末尾附上教程、阶段索引和验证台账。文中标为“本地”的 `out/` 路径以 BSP 实验仓库为根目录，保存原始日志或构建工件。当前 Linux 分支随附 [逐提交验证台账](commit-validation.tsv) 和 [35 阶段复验记录](visionsix2-35-stage-revalidation-20261201.md)。

这份教程按 Git 历史从早到晚阅读。起点是 `a75cb869a8cc` 的下一笔 `5c11d3eb63f9`，终点是 `42ebbeefea13`，对应本地学习分支 `visionsix2-soc-bringup-atomic-20261128`。本文从已有 SPL、OpenSBI 和 U-Boot 能在 v1.3B 板上引导 Linux 开始。首启属于训练框架的 Stage 06，串口交互和设备功能属于 Stage 07 及其后的运行时验收。S1–S35 是 Linux 移植子阶段的旧编号。

## 阅读路线

1. [001–022：首启、UART0、复位和四核](#启动与uart0)
2. [023–051：缓存、AON、I²C、电源、SD 和以太网](#缓存与基础外设)
3. [052–081：PCIe、USB、ISP 和 VOUT 的资源依赖](#pcie与媒体资源)
4. [082–115：GPIO、看门狗、RTC、SPI、TRNG 和温度](#板上设备)
5. [116–138：DMA、密码引擎和 CAN](#dma密码引擎与can)
6. [139–151：显示、GPU 和音频](#显示gpu与音频)
7. [三个案例的完整证据链](#三个案例的完整证据链)
8. [如何重做一个检查点](#如何重做一个检查点)

每条编号对应一笔提交。先读实际改动、动机和收益，再按 **源码入口** 和 **读法与验证** 追代码。把标题中的 SHA 和文件路径放进 `git show <SHA> -- <文件路径>` 可看到本次变化，用 `git show <SHA>:<文件路径>` 可看当时完整文件。源码路径均以 Linux 学习工作树为根目录。

**读法与验证** 写的是建议检查与预期信号。**已有记录** 明确记录这笔实际做过的独立构建、RAM 启动或旧工件身份复核，RAM 日志里也保留失败。只有章末复盘和对应日志给出实测结论。各 commit 的 DT 输入分组可在逐提交台账查询。

先认清四个关口。**Binding** 约定 DT 怎么写。**DTS/DTSI** 声明 SoC 资源、板级连线与启用状态。**Kconfig/Makefile** 决定驱动能否进入构建，最终以生成的 `.config` 为准。**实板** 依次观察驱动绑定、资源状态、数据和恢复。151 笔共享 53 组已通过的 DT 输入检查，32 笔有独立原配置构建，38 笔有某类 RAM 实板记录（含失败、验证配置和隔离补丁）。每笔的证据类别可在台账按 SHA 查询。 [逐提交台账](commit-validation.tsv)

读 DTS 时，从 **consumer**（例如 UART）出发，顺着 `<&syscrg …>` 这样的 **phandle** 找到提供时钟或复位的 **provider**，再核对索引和父时钟。读日志时，区分 DT 的硬件 IRQ 号和 Linux 分配的 IRQ 编号，也区分设备的 DT 标签与 Linux 动态分配的名字。用设备的父路径和 MMIO 地址把两边对起来。

## 启动与UART0

**001–022 · S1/S3**。保持单核，先靠 SBI 看见内核，再用固定输入时钟证明 UART0 能双向交互。把 UART0 改成 Linux 管理的时钟与复位之后复测同一串口。随后验证普通重启和四核在线。这个顺序使“从哪一行开始沉默”成为可定位的问题。

### 001 · 独立单核 first light · `5c11d3eb63f9`

引入 Starsix 平台身份、专用最小 DTS 和 `visionsix2_first_light_defconfig`，以 SBI earlycon 输出。 **为什么** 第一次启动只需要识别固件交接、内核入口和 init 路径。 **收益** 固件、Image、DTB 与 initramfs 形成可独立重放的起点，UART 和 SMP 的问题留到各自检查点。

- **源码入口** `arch/riscv/boot/dts/starsix/zm7110-starsix-visionsix-2-v1.3b-first-light.dts`、`arch/riscv/configs/visionsix2_first_light_defconfig`。
- **读法与验证** 先读 first-light DTS 中唯一可运行的 U74 和专用 defconfig，再在日志里找 `Starting kernel`、`sbi0` 和 PID 1 标记。三行分别对应固件发出启动、Linux 早期输出和 initramfs 执行。
- **已有记录** 原配置构建 · sbi-first-light（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/sbi-first-light/`）、原配置 RAM · sbi-20261129-191110（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/sbi-20261129-191110/`）。

### 002 · 声明 PLIC 兼容串 · `e325eff6f2a2`

让 SiFive PLIC binding 接受 ZM7110 专用 compatible 和通用回退。 **为什么** DTS 既要表明是哪颗 SoC，也要表达组合遵循既有 PLIC 接口。 **收益** 可以复用 PLIC 驱动和 schema，审查时保留 SoC 身份。

- **源码入口** `Documentation/devicetree/bindings/interrupt-controller/sifive,plic-1.0.0.yaml`。
- **读法与验证** 在 schema 的 `items` 里核对专用串在前、`sifive,plic-1.0.0` 在后。用 003 中的 PLIC 节点匹配这个顺序，再以外设注册后的 IRQ 观察运行路径。

### 003 · 拆开 SoC 与板级最小 DT · `0e8f36820d88`

SoC DTSI 描述 hart、中断拓扑和固定 24 MHz 的 DW UART0，v1.3B DTS 补板级内存和控制台选择。 **为什么** 要把 CPU/MMIO 等芯片资源与具体板卡接线分开，并给 UART 过渡期一个已知输入。 **收益** 在整个时钟树引入前就能测试正常 UART 控制台，后续板级覆盖也有明确落点。

- **源码入口** `arch/riscv/boot/dts/starsix/zm7110.dtsi`、`arch/riscv/boot/dts/starsix/zm7110-starsix-visionsix-2-v1.3b.dts`。
- **读法与验证** 先顺着板级 `stdout-path` 与 serial alias 找到 `serial@10000000`，再核对 `clock-frequency = <24000000>` 和父中断。此处可检查 DTB，双向交互等 004 的配置闭合。

### 004 · 编入正常串口控制台 · `4f9a51335dc4`

新增 `visionsix2_min_defconfig`，内建 8250 console 与 DesignWare 挂接，串口槽位为一。 **为什么** 早期打印走的是 SBI，正常 Linux 控制台要完成 UART 驱动探测和输入路径。 **收益** 同一板可用唯一标记回显检验 `ttyS0` 的 RX/TX，给时钟接管建立对照。

- **源码入口** `arch/riscv/configs/visionsix2_min_defconfig`。
- **读法与验证** 在生成配置中核对 `SERIAL_8250_CONSOLE`、`SERIAL_8250_DW` 和串口槽位。实板在 `ttyS0` 启用后输入唯一标记，以程序返回 `got:` 为双向验收。
- **已有记录** 原配置构建 · fixed-clock-uart0-reproduction（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/fixed-clock-uart0-reproduction/`）、旧工件身份复核 · fixed-20261129-230814（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/fixed-20261129-230814/`）。

### 005 · 声明 ZM7110 UART 资源接口 · `2a3f1147537a`

在 DW APB UART schema 接纳 ZM7110 compatible 组合，并使其适用与 JH7110 同一条 reset 约束。 **为什么** 时钟和复位接入前先让设备描述具备明确身份。 **收益** 仍复用现有 DW/8250 路径，同时能审核板上加载的 DTB 是否用了目标节点。

- **源码入口** `Documentation/devicetree/bindings/serial/snps-dw-apb-uart.yaml`。
- **读法与验证** 读 schema 的条件分支，检查 `starsix,zm7110-uart` 会进入与 JH7110 同一条 reset 规则。用 014 的 compatible 和 resets 对照，记录 schema 检查与 UART 回显两个结果。

### 006 · 定义 SYSCRG、PLL 与 syscon 契约 · `af61863e99c4`

加入 binding 及 clock/reset ID 头文件。 **为什么** 消费者用数字索引请求 provider 的输出，驱动表和 DTS 必须对同一索引有共同解释。 **收益** 把接口变成可交叉核对的符号，可早于驱动启用做结构审查。

- **源码入口** `Documentation/devicetree/bindings/clock/starsix,zm7110-syscrg.yaml`、`include/dt-bindings/reset/starsix,zm7110-crg.h`。
- **读法与验证** 把 SYSCRG 的 `clock-names` 对应到父输入，再顺着 clock/reset 头文件核对 UART0 的索引。两个 provider 都使用编号，编号属于各自接口空间。

### 007 · 实现共享 ZM71x0 时钟操作 · `e99a23e1f29d`

实现 gate、divider、mux、相位及索引查找等通用操作。 **为什么** 几个时钟域重复使用同类寄存器字段，分散实现会增加读改写差异。 **收益** 各域主要提交拓扑和标志，共享操作集中处理并审核。

- **源码入口** `drivers/clk/starsix/clk-starsix-zm71x0.c`、`drivers/clk/starsix/clk-starsix-zm71x0.h`。
- **读法与验证** 选一个 gate 和一个 mux/分频输出，跟到共享读改写与时钟操作表。看更新字段时怎样保留同寄存器中的其他位，时钟消费者在 014 提供实际试验。

### 008 · 注册 PLL provider · `802da685ed7e`

加入 ZM7110 PLL 驱动，向下游提供 PLL 输出。 **为什么** SYSCRG 的若干根时钟需要已知父频率，才能计算分频和工作速率。 **收益** Linux 时钟框架可以从源头追踪速率，后续不必把每个消费端都伪装成固定时钟。

- **源码入口** `drivers/clk/starsix/clk-starsix-zm7110-pll.c`。
- **读法与验证** 沿 PLL 驱动的输出注册追到 011 的 syscon 子节点和 SYSCRG 引用。检查输出索引与父输入速率。建立消费者频率对照时，从 PLL 往下逐级核对。

### 009 · 接入系统时钟树 · `90e86c24dfa0`

按 SYSCRG 硬件表注册系统总线与外设时钟，以振荡器及 PLL 输出等为父源。 **为什么** 有源时钟后还需要给 UART 等输出建立父子、门控和分频关系。 **收益** UART、GPIO 和后续外设可以在同一时钟模型下声明各自依赖。

- **源码入口** `drivers/clk/starsix/clk-starsix-zm7110-sys.c`。
- **读法与验证** 在时钟表定位 UART0 core/APB 两项，再沿各自父引用回溯。把“APB 可访问”与“波特率可计算”写成两项检查，014 用实际接管验证它们的组合。

### 010 · 实现 ZM7110 reset provider · `b27b04aed91c`

加入 ZM71x0 共用复位操作与 ZM7110 对应驱动。 **为什么** 正确的时钟只能让寄存器有机会工作，外设仍可能被复位线保持在 reset。 **收益** 消费者按 reset ID 请求复位，驱动探测不再隐式依赖启动固件留下的状态。

- **源码入口** `drivers/reset/starsix/reset-starsix-zm7110.c`、`drivers/reset/starsix/reset-starsix-zm71x0.c`。
- **读法与验证** 追踪 reset 控制器的注册、assert/deassert 及状态确认。到 014 核对 UART0 APB 和 core reset 都引用该 provider，驱动接管后的往返收发是最终观察。

### 011 · 在 SoC DT 实例化系统资源 · `d3231f9610f0`

加入 SYSCRG、系统 syscon、PLL 子节点和外部 fixed-clock 占位。 **为什么** 源码中的 provider 要靠真实硬件节点及父引用才能实例化。 **收益** 把寄存器归属、PLL 和 SYSCRG 输入画进同一 DT 图，UART 切换前就可以核对 phandle。

- **源码入口** `arch/riscv/boot/dts/starsix/zm7110.dtsi`。
- **读法与验证** 在编译后的 DTB 跟 SYSCRG 的 PLL 父引用，检查 syscon 子节点与 `#clock-cells`、`#reset-cells`。板级 fixed-clock 仍需结合 012 检查频率。

### 012 · 给板级参考时钟赋值 · `17ef71acd985`

在 v1.3B 补 SYSCRG 所需的 GMAC1、音频等固定参考频率。 **为什么** SoC 能描述输入接口，具体频率由板级实现决定。 **收益** 驱动读取的是板级数值，换板时可以只覆盖 DTS。核对最终 DTB 中的数字可发现单靠 `dtc` 看不出的错误。

- **源码入口** `arch/riscv/boot/dts/starsix/zm7110-starsix-visionsix-2-v1.3b.dts`。
- **读法与验证** 用反编译 DTB 核对 GMAC1 RGMII/RMII 参考的 125 MHz/50 MHz，并抽查一条音频参考。若 DTB 来自旧镜像，源 DTS 中的数值不会出现在实际工件中。

### 013 · 补 UART 接管的内建依赖 · `3d6f191fd577`

最小配置开启 `MFD_SYSCON` 和 `RESET_CONTROLLER`。 **为什么** PLL 路径依赖 syscon，复位消费者依赖 reset 框架，启动串口需要在早期拿到资源。 **收益** 把构建缺依赖和 DT 配线错误分开。先检查最终 `.config` 和符号，再切换 UART 节点。

- **源码入口** `arch/riscv/configs/visionsix2_min_defconfig`。
- **读法与验证** 比较 defconfig 与构建后的 `.config`，再检查 `vmlinux` 是否有 PLL、SYSCRG 和 reset 实现。这样能在上板之前发现 Kconfig 依赖未满足。

### 014 · 把 UART0 改为 Linux 管理 · `61e900a72531`

去掉固定频率属性，引用 SYSCRG 的 `baudclk`、`apb_pclk` 及 APB/core 两条复位。 **为什么** 固定时钟版借用了固件状态，Linux 接管需要明确取得总线和波特率时钟并处理复位。 **收益** 同一串口走完真实资源链。若 SBI 仍有字而正常控制台沉默，可聚焦 UART probe、父频率、复位和控制台切换。

- **源码入口** `arch/riscv/boot/dts/starsix/zm7110.dtsi`。
- **读法与验证** 对照父提交观察 UART 只在资源描述处切换。固定 Image/DTB 配对方式和 initramfs，找同一个 MMIO 串口的启用行，再验证 `got:`。
- **已有记录** 原配置构建 · linux-clock-uart0（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/linux-clock-uart0/`）、原配置 RAM · linux-clock-20261130-072059（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/linux-clock-20261130-072059/`）。

### 015 · 定义系统 pinctrl 和 GPIO binding · `979176267283`

给 pinmux 编码及 system controller 节点约束建立标准接口。 **为什么** 同一 pad 可选择不同外设功能，GPIO 消费者还需要统一的行号和极性表达。 **收益** 可从板级声明追踪到 pinctrl 路由，减少裸数值在多个驱动间复制。

- **源码入口** `Documentation/devicetree/bindings/pinctrl/starsix,zm7110-sys-pinctrl.yaml`。
- **读法与验证** 拆解一条 `pinmux` 编码里的 pad、输出、方向和输入选择。对照 binding 的 `#gpio-cells`，理解为什么 GPIO 行号和信号复用编码是两套参数。

### 016 · 实现系统 pinctrl 和 GPIO provider · `653507843916`

加入 ZM7110 共用 pinctrl/GPIO 实现与 SYS 实例，包括方向、pad 配置和 IRQ 路径。 **为什么** 重启线和后续外设都需要 Linux 实际控制管脚。 **收益** 可以先证明通用 GPIO provider，再单独验证板上的某一条线。

- **源码入口** `drivers/pinctrl/starsix/pinctrl-starsix-zm7110-sys.c`、`drivers/pinctrl/starsix/pinctrl-starsix-zm7110.c`。
- **读法与验证** 对照共用 pinctrl 操作和 SYS 实例描述。检查注册出来的 GPIO provider 与 SoC 节点是否相符，再用 019 的实际 reset 动作验证输出路径。

### 017 · 描述实际 SYS GPIO 控制器 · `bb24551319fd`

在 SoC DTSI 补该控制器的寄存器、时钟、复位及父中断等资源。 **为什么** 驱动已能处理 GPIO，必须定位到 ZM7110 上的实际实例。 **收益** 板级 DTS 能通过 `&sysgpio` 引用同一个 provider，GPIO 和 pinmux 保持同源。

- **源码入口** `arch/riscv/boot/dts/starsix/zm7110.dtsi`。
- **读法与验证** 找 `&sysgpio` 的定义，分别沿时钟、复位和 IRQ 引用核对资源。重新反编译板级 DTB 时，检查 018 的 GPIO phandle 是否指到这个实例。

### 018 · 接入板级重启线 · `99cf18b7c5ea`

创建 `gpio-restart` 消费者，指向 SYS GPIO 35、有效高。 **为什么** Linux 的重启请求需要落到 v1.3B 实际复位控制线上。 **收益** 用通用重启驱动表达板级关系，可通过普通 reboot 验证回到固件链。

- **源码入口** `arch/riscv/boot/dts/starsix/zm7110-starsix-visionsix-2-v1.3b.dts`。
- **读法与验证** 检查 `gpios` 里的 35、`GPIO_ACTIVE_HIGH` 和处理程序优先级。验证时记录 Linux reboot 后的 SPL/OpenSBI/U-Boot 序列，以完整返回提示符为准。

### 019 · 启用 GPIO restart 检查点 · `2b82451f74d7`

内建 pinctrl 和 GPIO restart 支持，保持本轮无 SMP。 **为什么** 连线写进 DT 后仍需要重启处理程序真正注册。 **收益** 能先验证重启路径；若以后四核镜像无法重启，已有单核对照。

- **源码入口** `arch/riscv/configs/visionsix2_min_defconfig`。
- **读法与验证** 核对 `POWER_RESET_GPIO_RESTART` 与 pinctrl 内建。与 014 对照保留同一个 UART0，正常 reboot 后等待 `StarFive #`。
- **已有记录** 原配置构建 · gpio-restart（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/gpio-restart/`）、原配置 RAM · gpio-restart-20261130-073029（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/gpio-restart-20261130-073029/`）。

### 020 · 描述四个 U74 hart · `186c42aa3869`

补齐 hart 1–4 的 CPU、中断控制器以及 PLIC 连接上下文。 **为什么** SBI 能启动哪颗 hart 与 Linux 能描述、管理哪些 CPU 是不同环节。 **收益** 硬件拓扑先独立可审查，SMP 仍可延后打开。

- **源码入口** `arch/riscv/boot/dts/starsix/zm7110.dtsi`。
- **读法与验证** 对照每颗 U74 的 `reg`、本地中断控制器和 PLIC context。确认 DT 的 hart ID 1–4 和 021 启动后 Linux 的逻辑 CPU 编号 0–3 对应不同编号体系。

### 021 · 启用四核 SMP · `95995784a64b`

开启 `SMP`、四 CPU 上限和 RISC-V ticket spinlock。 **为什么** 有启动、串口和重启基线后，才适合引入并发及次核拉起。 **收益** 可对照 SBI HSM 和 Linux online 列表定位次核问题，保留控制台作为调试信道。

- **源码入口** `arch/riscv/configs/visionsix2_min_defconfig`。
- **读法与验证** 查看启动日志的次核拉起，再读 `/sys/devices/system/cpu/online`。将 UART 往返与重启一并复测，避免只凭配置里的 CPU 上限给结论。
- **已有记录** 原配置构建 · four-hart-smp（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/four-hart-smp/`）、原配置 RAM · smp-20261130-073137（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/smp-20261130-073137/`）。

### 022 · 把启动顺序写进内核文档 · `5675d6d5e713`

加入 `Documentation/arch/riscv/starsix-stages.rst`。 **为什么** 后来者需要知道各阶段用哪套工件、每个检查点看什么。 **收益** 让首启、UART、重启、SMP 成为可复用的实验流程。

- **源码入口** `Documentation/arch/riscv/starsix-stages.rst`。
- **读法与验证** 用内核文档中的构建目标和运行顺序回查前面几个 checkpoint，列出每一步的输入工件和期望输出。这笔以文档核对验收。


**检查点复盘。** 001 的 SBI 输出达到 `VISIONSIX2_INIT_REACHED`。004 的固定时钟工件录到命令回显，旧身份文件有误，已通过重建比较复核。014 切到正常 `ttyS0` 后仍能回显唯一标记。019 的重启串口经过 SPL 和 OpenSBI 回到 U-Boot。021 的 `online` 为 `0-3`，这里是 Linux CPU 编号，DT 用的是物理 hart ID。 [五个首启检查点及工件身份](visionsix2-soc-atomic-stage-index.md#首启与-uart0-检查点)

## 缓存与基础外设

**023–051 · S2、S4–S8**。先补中断和缓存维护前提，再接 AON 时钟、板级管理总线、供电、存储与网络。观察顺序从 provider 注册走到消费者读回，能避免把枚举当作数据验证。

### 023 · 定义 composable cache binding · `5dda20f48910`

新增 ZM7110 L2 cache 节点 schema，描述 MMIO、ECC 中断顺序及缓存几何。 **为什么** 中断数组有位置语义，条数和顺序都要与驱动索引一致。 **收益** 可以用 binding 与 DT 对照审查，及早识别索引错位。

- **源码入口** `Documentation/devicetree/bindings/cache/starsix,zm7110-ccache.yaml`。
- **读法与验证** 对照 schema 示例的四个 IRQ 项与 025、027 的实际数组。用绑定约束判断哪种输入满足契约，再看驱动用哪些项。

### 024 · 实现 L2 cache 驱动 · `faf6bca6b122`

加入缓存能力探测、ECC 中断及适用配置下的非标准缓存维护路径。 **为什么** Linux 需要识别控制器，非一致 DMA 使用者还需要适当的 cache maintenance。 **收益** ECC 可以由 Linux 观察，DMA 一致性具备软件基础。验证后一项还需实际搬运数据。

- **源码入口** `drivers/cache/starsix_ccache.c`。
- **读法与验证** 把 probe 的能力读取、ECC IRQ 注册和条件编译的 cache maintenance 分开看。分别用设备绑定、中断注册与后续 DMA 读回证明各自路径。

### 025 · 挂入缓存节点初版 · `53d16c462487`

在 DT 加入 L2 几何、MMIO 和最初的三项中断。 **为什么** 驱动必须在 DT 找到这个 L2 实例并取得相应资源。 **收益** 控制器进入可编译 DT，同时形成可与下一次 IRQ 修正对照的版本。

- **源码入口** `arch/riscv/boot/dts/starsix/zm7110.dtsi`。
- **读法与验证** 在父版和本版 DT 中定位 `cache-controller@2010000`。关注节点所在层级和三项 IRQ 配置，保留给 027 做直接结构对照。

### 026 · 开启缓存控制器配置意图 · `5022d00f5978`

在最小 defconfig 加 `STARSIX_CCACHE=y`。 **为什么** 节点出现后还需要驱动进入镜像。 **收益** 把启用点标出来，可以用生成的 `.config` 核验。此处缺 `CACHEMAINT_FOR_DMA`，单写 defconfig 未形成闭包。

- **源码入口** `arch/riscv/configs/visionsix2_min_defconfig`。
- **读法与验证** 在实际生成配置搜索 `STARSIX_CCACHE`，再读 `drivers/cache/Kconfig` 的依赖。预期此阶段的 defconfig 请求被过滤，先处理构建缺口。

### 027 · 纠正 L2 ECC 中断拓扑 · `1e66da1a1127`

把缓存节点移入 `soc` 并改为 `<1>, <3>, <4>, <2>`。 **为什么** 节点要继承正确的中断父级，数组还须按驱动索引保留位置。 **收益** 硬件描述和编译依赖可以分别排查。加配置补丁的工件实板看到驱动及三条 ECC 中断，原工件的绑定失败仍保留。

- **源码入口** `arch/riscv/boot/dts/starsix/zm7110.dtsi`。
- **读法与验证** 对比 cache 节点的新父层级和四项 IRQ。板测原工件与配置补丁工件用的是同一 DT 修订，比较 `readlink` 输出及三条 `ccache_ecc` 行。
- **已有记录** 原配置构建 · s2-cache（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/s2-cache/`）、验证构建 · s2-cache-fix（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/s2-cache-fix/`）、原配置 RAM · s2-cache-20261130-202307（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s2-cache-20261130-202307/`）、源码补丁 RAM · s2-cache-fix-20261130-212123（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s2-cache-fix-20261130-212123/`）。

### 028 · 声明 AONCRG binding · `afa21ff34400`

定义 AON 时钟与复位接口及命名父时钟。 **为什么** always-on 是域名，域内输出仍依赖振荡器和其他 CRG 输出。 **收益** 可逐项核对其参考输入，为 RTC、GMAC0 等消费者建立可追溯的资源表。

- **源码入口** `Documentation/devicetree/bindings/clock/starsix,zm7110-aoncrg.yaml`。
- **读法与验证** 列出 AONCRG binding 的各个输入名，按来源标记为板上振荡器、外部 PHY 或 SYSCRG 输出。用 030、031 检查每项是否有实际定义。

### 029 · 实现 AON 时钟及复位 provider · `94e2cc95a3f1`

注册 AON 门控、分频、mux 和域内 reset controller，复用共享时钟操作。 **为什么** 消费者需要 AON 域实际输出，只有节点无法完成 `clk_get`。 **收益** RTC 和 GMAC0 可以共同使用框架管理的时钟，失败时能先验证 provider。

- **源码入口** `drivers/clk/starsix/clk-starsix-zm7110-aon.c`。
- **读法与验证** 从 `zm7110_aoncrg_probe` 跟到共享 clock ops 和 reset 注册。板测先看 AON provider 是否绑定，RTC 与 GMAC 再各自验证数据。

### 030 · 补 AON 实例及跨域连接 · `6166c02b6e98`

在 DTSI 放入 AONCRG 节点，指定资源和父输入，包括 SYSCRG 输出。 **为什么** AON 的若干输出从系统侧带入时钟，名称和引用要在板上形成完整树。 **收益** 从 DTS 能追到总线和参考源，区分 provider 未绑定与父时钟不完整。

- **源码入口** `arch/riscv/boot/dts/starsix/zm7110.dtsi`。
- **读法与验证** 对照 `clock-names` 与 `clocks` 的位置，尤其是来自 SYSCRG 的总线和 GTX。注意引用的是 SYSCRG 输出，后文 S13 的 STGCRG 有自己的节点。

### 031 · 补 AON 三个板级频率 · `54a871af40f3`

给 RTC oscillator、GMAC0 RGMII RX、RMII 参考分别填 32,768 Hz、125 MHz、50 MHz。 **为什么** fixed-clock 存在标签仍不能说明其频率，错速率可能直到消费者运行才表现出来。 **收益** 在 AON 启用前形成有数字的依赖闭包，后续 RTC 和 GMAC 测试有可核实的输入。

- **源码入口** `arch/riscv/boot/dts/starsix/zm7110-starsix-visionsix-2-v1.3b.dts`。
- **读法与验证** 在目标 DTB 搜索三个输入的 `clock-frequency`。按 32768、125000000、50000000 分别到 RTC oscillator、RGMII RX、RMII 参考查对应关系。

### 032 · 编入 AON provider · `cb712506c08a`

启用 `CLK_STARSIX_ZM7110_AON`。 **为什么** 到此描述、父频率和驱动齐全，可以把 AON 当作第一个独立实体检查。 **收益** 先看到 AONCRG 绑定，再去查 RTC 走时或 GMAC0 链路时，范围更小。

- **源码入口** `arch/riscv/configs/visionsix2_min_defconfig`。
- **读法与验证** 在工件的 `.config` 确认 AON 内建，再查看 `17000000.clock-controller` 的 driver 链接。消费者的实际走时或收发在各自阶段取证。
- **已有记录** 原配置构建 · s4-aon（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/s4-aon/`）、原配置 RAM · s4-aon-20261130-202459（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s4-aon-20261130-202459/`）。

### 033 · 列出片上 I²C 控制器 · `da6ef8937acb`

在 SoC DTSI 描述六个 I²C 实例及资源。 **为什么** 控制器位置和 IRQ 固定在 SoC，哪个实例接板载器件取决于板。 **收益** 统一维护地址与时钟，板级 DTS 可只选择实际使用的控制器。

- **源码入口** `arch/riscv/boot/dts/starsix/zm7110.dtsi`。
- **读法与验证** 对比 I²C0–5 的资源元组与默认状态。先定位 I²C5 的 MMIO 节点，给后续寻找 Linux adapter 父设备准备锚点。

### 034 · 开启 DesignWare I²C · `7c5be7737fb0`

在 defconfig 加 I²C 和 DesignWare core。 **为什么** 板上已有兼容控制器，可复用通用控制器实现。 **收益** 为管理总线上 PMIC 等设备提供标准 adapter，板测可先看 adapter 是否注册。

- **源码入口** `arch/riscv/configs/visionsix2_min_defconfig`。
- **读法与验证** 从 defconfig 的 I²C/DesignWare 配置追到平台适配对象。生成配置生效后，035 的节点启用才会让 sysfs 出现对应 adapter。

### 035 · 启用板上 I²C5 · `385d49f84237`

在 v1.3B 为 I²C5 设 100 kHz、SDA hold 和信号下降时间。 **为什么** 控制器的传输时序须与这块板的总线设计配套。 **收益** 可以独立确认物理控制器的绑定。日志的 `i2c-0` 是 Linux 分配的编号，核对 sysfs 父路径才能确认它是 I²C5。

- **源码入口** `arch/riscv/boot/dts/starsix/zm7110-starsix-visionsix-2-v1.3b.dts`。
- **读法与验证** 检查 I²C5 的频率和时序属性，再从 Linux `i2c-0` 的 sysfs 父设备追到 `12050000.i2c`。本阶段的原 DTB 只要能证明 adapter。
- **已有记录** 原配置构建 · s5-i2c（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/s5-i2c/`）、原配置 RAM · s5-i2c-20261130-223513（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s5-i2c-20261130-223513/`）。

### 036 · 编入 AXP15060 所需子系统 · `da8cfc342b27`

开启 AXP20x I²C MFD 和 regulator。 **为什么** I²C 只送寄存器事务，PMIC 还需 MFD 分派和 regulator 驱动管理电源轨。 **收益** 电源有统一的启用、读回和消费者接口，后续可按供电依赖排查。

- **源码入口** `arch/riscv/configs/visionsix2_min_defconfig`。
- **读法与验证** 确认 AXP MFD 与 regulator 两层确实编入。等 037 的 PMIC 子节点挂上同一 adapter 后，再检查 regulator 名称与电压。

### 037 · 声明板级 AXP15060 与电源轨 · `612a7f841aa2`

在 I²C5 下接入 PMIC，描述 CPU 与 3.3 V 等电源。 **为什么** 型号、地址及轨的板级用途不能从裸 I²C controller 推出。 **收益** 可核对芯片身份、电源轨名和电压，并为后续 HDMI 电源描述复用 PMIC 节点。

- **源码入口** `arch/riscv/boot/dts/starsix/zm7110-starsix-visionsix-2-v1.3b.dts`。
- **读法与验证** 从 I²C5 下的 PMIC 节点跟到 DCDC 电源轨定义。板测按 `0-0036` 确认绑定，并对照 3300000、900000 µV 的读回。
- **已有记录** 原配置构建 · s6-pmic（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/s6-pmic/`）、原配置 RAM · s6-pmic-20261130-223535（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s6-pmic-20261130-223535/`）。

### 038 · 定义 DW MMC 的 ZM7110 binding · `3738ea19e885`

建立 compatible 和总线、卡接口时钟等资源约定。 **为什么** 通用 DW MMC 核心还需 SoC 专用时序和配套资源。 **收益** 可以在写板级卡槽前明确驱动需要怎样的 host 节点。

- **源码入口** `Documentation/devicetree/bindings/mmc/starsix,zm7110-mmc.yaml`。
- **读法与验证** 用 schema 对照 040 的 `biu` 和 `ciu` 排序。前者对应总线接口，后者由 glue 用来取得卡接口速率，两者分别核对。

### 039 · 加入 MMC SoC glue · `f5d40b35d8a9`

在 DW MMC 上加 ZM7110 平台驱动，处理 `ciu` 速率与采样相位调节。 **为什么** host 正常注册后，高速模式仍可能因采样窗口偏离而读错。 **收益** 通用 MMC 核心承担协议，SoC glue 单独维护时钟与 tuning，便于从低速逐步验证到高速。

- **源码入口** `drivers/mmc/host/dw_mmc-starsix.c`。
- **读法与验证** 追踪 `ciu` 的速率读取与采样相位查找。数据验证从卡枚举走到固定长度只读比较，高速 tuning 的结果单独记录。

### 040 · 声明两套 MMC host · `2ba578ab730f`

在 DTSI 放入两路 host 的寄存器、IRQ、命名时钟并默认禁用。 **为什么** 片上两路控制器不等于板上两路都可用。 **收益** 每块板可单独选控制器和介质类型，减少无连接实例的探测噪声。

- **源码入口** `arch/riscv/boot/dts/starsix/zm7110.dtsi`。
- **读法与验证** 比较两个 host 的地址、IRQ 和时钟，再看哪个节点在 SoC 层默认禁用。下一笔板级覆盖需引用同一个标签。

### 041 · 把 MMC 支持编进镜像 · `c3384ba968b1`

开启 MMC、DW 核心、平台层与 Starsix glue。 **为什么** host 架构各层都要在内核可用，才可能发现插卡。 **收益** 先核对编译闭包，再通过下一笔引入卡槽差异。

- **源码入口** `arch/riscv/configs/visionsix2_min_defconfig`。
- **读法与验证** 核对 MMC、DW core、PLTFM 与 Starsix glue 的最终配置，确认测试镜像包含目标 host 驱动。卡检测留到 042。

### 042 · 启用 v1.3B 的 SD 卡槽 · `d77a6c63b212`

启用 DT 的 `mmc1`，配置四线 SD、卡检测 GPIO、能力和上电等待。 **为什么** 卡槽走线、检测脚和电源稳定时间属于具体板卡。 **收益** 能按 host → 卡检测 → 块设备分层检查。DT 标签 `mmc1` 与 Linux 枚举出来的 `mmc0` 可以同时成立。

- **源码入口** `arch/riscv/boot/dts/starsix/zm7110-starsix-visionsix-2-v1.3b.dts`。
- **读法与验证** 检查 `&mmc1`、四位总线、卡检测 GPIO 和 200 ms 上电等待。实板依次记录 host、卡识别和 `/sys/block/mmcblk*`。

### 043 · 把 ext4 加进内核 · `ffb7e7373e89`

启用 `EXT4_FS`。 **为什么** 块设备出现仅证明传输通路，ext4 根分区还需要文件系统驱动。 **收益** 以后可用同一内核从 ext4 读文件或挂载根分区，文件系统故障与 SD 枚举故障可以分辨。

- **源码入口** `arch/riscv/configs/visionsix2_min_defconfig`。
- **读法与验证** 先在 `/proc/filesystems` 验证 ext4 注册。有测试介质时先确认块设备父路径，再准备只读文件检查或独立根分区试验。
- **已有记录** 原配置构建 · s7-mmc（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/s7-mmc/`）、原配置 RAM · s7-mmc-20261130-223557（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s7-mmc-20261130-223557/`）。

### 044 · 定义 ZM7110 DWMAC binding · `71fa69adf0b5`

描述 SoC compatible、时钟、复位及系统控制资源。 **为什么** MAC 与 PHY 之间还依赖 SoC 接口选择与板级 RGMII 时序。 **收益** 用可核对的 DT 接口连接 stmmac 与板级属性。

- **源码入口** `Documentation/devicetree/bindings/net/starsix,zm7110-dwmac.yaml`。
- **读法与验证** 从 binding 检查 clocks/resets 与平台控制属性。对照 046 的 SoC 节点与 048 的 PHY 板级节点，看两层职责怎样分开。

### 045 · 加入 stmmac 的 Starsix glue · `ddef0486b2b3`

实现 PHY 接口模式、TX/GTX 时钟及系统控制选择。 **为什么** 通用 MAC 处理帧，SoC glue 负责这颗芯片的数据接口与时钟配合。 **收益** 可以把 PHY 载波、MAC/DMA 初始化和帧收发分别定位。

- **源码入口** `drivers/net/ethernet/stmicro/stmmac/dwmac-starsix.c`。
- **读法与验证** 从平台 probe 跟 `starsix_dwmac_set_mode` 及命名 TX/GTX 时钟获取。可把“PHY 已协商、MAC 还无法传输”定位到 MAC、时钟或 DMA 初始化。

### 046 · 描述双 GMAC 控制器 · `5f97012136fd`

在 SoC DTSI 加入两个控制器及各自 IRQ、时钟和复位。 **为什么** 两口资源来自不同 DT 实例，尤其 GMAC0 和 GMAC1 的时钟路径有别。 **收益** 双口测试可用具体 MMIO 节点追踪，避免依赖现场接口名排序。

- **源码入口** `arch/riscv/boot/dts/starsix/zm7110.dtsi`。
- **读法与验证** 分别从两个 MMIO 节点追各自 IRQ 和资源，复查 GMAC0 跨 AON/SYS 与 GMAC1 系统域的引用。实板记录接口名时附上父地址。

### 047 · 开启 Linux Ethernet 软件栈 · `c3ce4b2af552`

编入网络、IPv4、stmmac、Starsix glue 和 Motorcomm PHY 支持。 **为什么** MAC、PHY 与上层协议要同时可用，ICMP 才能作为端到端证据。 **收益** 可从链路状态一路查到实际 short-packet 收发。

- **源码入口** `arch/riscv/configs/visionsix2_min_defconfig`。
- **读法与验证** 在构建配置核对 stmmac、Starsix glue、Motorcomm 与 IPv4。板测先读 carrier，确认对端在同网段后才发有界 ICMP。

### 048 · 接上两口板级 PHY · `c463f79f494d`

在 v1.3B DTS 启用两个 GMAC，配置 RGMII、MDIO PHY 和各自板级属性。 **为什么** MAC DTSI 只知道控制器本身，PHY 地址与走线延迟由板决定。 **收益** 开始可分别验两路物理链路，也留下 RGMII 修正前的可运行基线。

- **源码入口** `arch/riscv/boot/dts/starsix/zm7110-starsix-visionsix-2-v1.3b.dts`。
- **读法与验证** 追两路 `phy-handle` 到 MDIO PHY，检查各自 `phy-mode` 与板级属性。基线测试记录 carrier、速率、每包应答与包计数。
- **已有记录** 原配置构建 · s8-enable（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/s8-enable/`）、原配置 RAM · s8-enable-20261130-224721（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s8-enable-20261130-224721/`）、原配置 RAM · s8-enable-20261201-072850（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s8-enable-20261201-072850/`）、原配置 RAM · s8-enable-20261201-073541（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s8-enable-20261201-073541/`）、原配置 RAM · s8-enable-20261201-073900（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s8-enable-20261201-073900/`）。

### 049 · 修正 GMAC1 RGMII 参数 · `cef3bf743317`

调整 GMAC1 TX 时钟配置和 Motorcomm PHY 参数，设置 RX 300 ps、TX 0 ps 等。 **为什么** 协商出载波后，RGMII 采样偏差仍可让实际帧丢失。 **收益** 同接线前后对照出现 Ping 从超时到 3/3。整组参数一同改动，证据归于该组合。

- **源码入口** `arch/riscv/boot/dts/starsix/zm7110-starsix-visionsix-2-v1.3b.dts`。
- **读法与验证** 用 `git show` 对照 GMAC1 的父选择、时序和驱动电流属性。用同一根线、同一对端及相同 ICMP 夹具前后复测，结论归于整组差异。
- **已有记录** 原配置构建 · s8-timing（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/s8-timing/`）、原配置 RAM · s8-timing-20261201-073958（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s8-timing-20261201-073958/`）。

### 050 · 保留 GMAC PHY 时钟 · `c02e08d83251`

将 `gmac_phy` 标为 `CLK_IS_CRITICAL`。 **为什么** PHY 依赖参考时钟，一般的未使用时钟清理可能在缺明确引用时关掉它。 **收益** 为 PHY 时钟保留明确策略。代价是保持开启，独立关钟故障仍需对照来证实。

- **源码入口** `drivers/clk/starsix/clk-starsix-zm7110-sys.c`。
- **读法与验证** 在 SYSCRG 表定位 `gmac_phy` 的 gate 标志。若要单独验这笔，比较内核清理未使用时钟后的 clock 状态与 PHY 链路，普通 Ping 只覆盖组合效果。
- **已有记录** 原配置构建 · s8-phy-clock（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/s8-phy-clock/`）、原配置 RAM · s8-phy-clock-20261201-074053（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s8-phy-clock-20261201-074053/`）。

### 051 · 给 MAC DMA 提供带超时的 reset · `73709e8ad95d`

设置软件复位位并轮询其清除，上限 3 秒，安装到 stmmac 平台回调。 **为什么** MAC 载波正常时 DMA 仍可能停在 reset，等待硬件完成是打开数据路径的前提。 **收益** DMA 可在有界时间内报告复位结果。共享 Starsix glue 的 ZM7100 也会走该回调，需跨平台回归才可确认影响。

- **源码入口** `drivers/net/ethernet/stmicro/stmmac/dwmac-starsix.c`。
- **读法与验证** 看 DMA 软件复位位如何置位、轮询和超时，再查回调安装位置。以 Linux 接口启用成功和数据来回作为观察，U-Boot TFTP 的复位日志另记。
- **已有记录** 原配置构建 · s8-dma-reset（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/s8-dma-reset/`）、验证构建 · s8-dma-cache-config（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/s8-dma-cache-config/`）、原配置 RAM · s8-dma-reset-20261201-074148（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s8-dma-reset-20261201-074148/`）、原配置 RAM · s8-dma-reset-20261201-194952（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s8-dma-reset-20261201-194952/`）、验证配置 RAM · s8-dma-cache-config-20261201-074243（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s8-dma-cache-config-20261201-074243/`）。


**检查点复盘。** S2 的中断描述修好后，原配置仍缺 cache maintenance。S5 板测看到 I²C5 绑定，S6 从 AXP15060 读到 3.3 V、0.9 V。S7 在对应生产检查点确认 host 注册和 ext4 可用，未见 SD 块设备。S8 双线末端两口各 3/3，应答和计数都增长。GMAC0 为 100 Mbit/s，GMAC1 为 1 Gbit/s。 [缓存前后对照及外设证据](visionsix2-soc-atomic-stage-index.md#按功能边界安排验证)

## PCIe与媒体资源

**052–081 · S13/S9/S20 与 S14/S15**。STG clock → PCIe PHY/host → VL805 → xHCI → USB 存储是一条可逐级观察的链。ISP 和 VOUT 则共享 PMU，各有独立时钟节点和板级参考频率。

### 052 · 定义 STGCRG 的 DT 接口 · `f79215dc9fff`

加入 STG 时钟和复位 binding。 **为什么** 高速总线的外设要请求 STG 域资源，DT 应先有统一的 provider 约定。 **收益** 各消费者可引用有名字的时钟与 reset ID，约束集中维护。

- **源码入口** `Documentation/devicetree/bindings/clock/starsix,zm7110-stgcrg.yaml`。
- **读法与验证** 从 STG schema 核对时钟输入、输出单元和 reset 单元，再看 057 如何实例化。可先做 DT 检查，PCIe 枚举是后续证据。

### 053 · 实现 STG 时钟 provider · `38418548f2c4`

用共享时钟操作注册 STG 输出并配合域内复位。 **为什么** PCIe、DMA 等外设依赖 STG，必须先提供承载它们的时钟域。 **收益** 可先做 provider 级检查，后续外设出错时缩小到自己的资源路径。

- **源码入口** `drivers/clk/starsix/clk-starsix-zm7110-stg.c`。
- **读法与验证** 在 STG 表挑一个 PCIe 或 SEC_AHB 输出，追其父时钟和共享操作。060 的板测用 STG 节点的绑定作为第一道关口。

### 054 · 实现 PCIe PHY provider · `4273b413e017`

加入 ZM7110 PCIe PHY 驱动与 generic PHY 接口。 **为什么** 数字 host 有自己的总线配置，物理层还要按 SoC 要求初始化。 **收益** 能区分 PHY 尚未准备好和 host 已启动但链路训练失败。

- **源码入口** `drivers/phy/starsix/phy-starsix-zm7110-pcie.c`。
- **读法与验证** 查看 generic PHY 的操作表、SoC 寄存器资源及注册路径。板测以 `10210000.phy` 的驱动链接为第一证据，再观察主控链路。

### 055 · 接入 PLDA PCIe host · `4cd43b31c663`

复用 PLDA 基础机制，加入 ZM7110 host 的资源初始化、链路和中断处理。 **为什么** 即使 PHY 已工作，Linux 仍需桥接窗口、配置访问和中断，才能枚举下游设备。 **收益** 从 link up 到枚举 PCI ID 各有观察点，VL805 可交给通用 PCI 驱动。

- **源码入口** `drivers/pci/controller/plda/pcie-starsix.c`。
- **读法与验证** 顺读 host probe、链路建立和 PLDA 中断接入。成功条件分成 host 绑定、link up 与 endpoint vendor/device 读回三项。

### 056 · 命名 PCIe pinctrl 信号 · `ae0b085bce5f`

在绑定头文件增加 PCIe 信号选择常量。 **为什么** PCIe 边带信号通过 pinmux，选择值需要与具体信号对应。 **收益** 引脚组可以用宏写出用途，审查时更容易查出路由错误。

- **源码入口** `include/dt-bindings/pinctrl/starsix,zm7110-pinctrl.h`。
- **读法与验证** 在 pinctrl 头文件找到新增的 PCIe 常量，再去 059 找其消费者。通过 DTS 预处理后的值核对宏有没有落到目标位置。

### 057 · 放入 STGCRG 节点 · `047777c1f931`

在 SoC DTSI 加入 STG 实例和父时钟。 **为什么** 驱动注册的代码必须与实际基址和输入相遇。 **收益** PCIe 的 clock/reset 引用能解析，STG 可先作为 provider 独立启用。

- **源码入口** `arch/riscv/boot/dts/starsix/zm7110.dtsi`。
- **读法与验证** 反编译 DTB 检查 STG node 及外部父时钟 phandle。若 PCIe 缺资源，先确认这里能解析，再看 PHY/host。

### 058 · 描述两路 PCIe host 与 PHY · `8ce87508aadc`

把 host、PHY、时钟复位、地址窗口和中断拓扑纳入 DTSI。 **为什么** 链路训练和枚举分别消耗多套资源，板级应只选择实际接出的实例。 **收益** 能够从 endpoint 的 PCI 树逐层追到控制器与 PHY。

- **源码入口** `arch/riscv/boot/dts/starsix/zm7110.dtsi`。
- **读法与验证** 对照两路 host 的 `phys`、窗口及中断映射。从 PCI 软件树读到的总线地址要回到各自窗口解释。

### 059 · 定义 PCIe0 引脚组 · `3ed8e300cab6`

在 DTSI 增加含 GPIO27、GPIO32 等配置的 PCIe0 pinctrl 组。 **为什么** host 需要在板级启用前有可选择的边带引脚配置。 **收益** 可单独审核 pad 配置，下一步再把组交给实际启用的 PCIe0 消费者。

- **源码入口** `arch/riscv/boot/dts/starsix/zm7110.dtsi`。
- **读法与验证** 在 DTSI 找 PCIe0 引脚组，读 GPIO27/32 的 pad 属性，再在 062 看 pinctrl 引用和独立 PERST GPIO。可以分别查路由和复位极性。

### 060 · 编入 STG 时钟驱动 · `f1f61d0fd573`

开启 `CLK_STARSIX_ZM7110_STG`。 **为什么** 在下游 host 启动前，需要先确认父 provider 自身能绑定。 **收益** STG 绑定、四核 shell 与 reboot 可作为独立检查点。

- **源码入口** `arch/riscv/configs/visionsix2_min_defconfig`。
- **读法与验证** 生成配置里确认 STG 选项，再从 `10230000.clock-controller` 查看绑定。此时首先验时钟域，PCIe 训练依赖后续配置与板级 enable。
- **已有记录** 原配置构建 · s13-stg（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/s13-stg/`）、原配置 RAM · s13-stg-20261130-212211（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s13-stg-20261130-212211/`）。

### 061 · 编入 PCIe 及 DMA 一致性依赖 · `92b3df7cced0`

启用 PCI、MSI、PLDA、Starsix host、generic PHY，并打开非一致 DMA 与 cache maintenance。 **为什么** PCIe 枚举需要 host/PHY，实际 DMA 还需要合适的缓存同步路径。 **收益** 构建上闭合 PCIe 子系统，同时补上 026 期望的 cache 配置依赖。枚举不能代替 DMA 数据校验。

- **源码入口** `arch/riscv/configs/visionsix2_min_defconfig`。
- **读法与验证** 把 PCI host、generic PHY、MSI 与非一致 DMA 配置分列核对。回到 026 检查 `STARSIX_CCACHE` 此时能否保留在最终配置。

### 062 · 在 v1.3B 启用 PCIe0 · `e8be6bd0d6d7`

选用 PCIe0、引用引脚组，描述低有效 PERST，并保留 PCIe1 禁用。 **为什么** 板级可用性与 endpoint 的复位线由实际连线决定。 **收益** host 可训练链路并枚举 VL805。PCIe1 的问题不会干扰这一轮。

- **源码入口** `arch/riscv/boot/dts/starsix/zm7110-starsix-visionsix-2-v1.3b.dts`。
- **读法与验证** 在板级 DT 对照 PCIe0 的 `okay`、PCIe1 的 `disabled` 和 PERST 极性。板测检查 `1106:3483`、5.0 GT/s 与 ×1。
- **已有记录** 原配置构建 · s9-pcie（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/s9-pcie/`）、原配置 RAM · s9-pcie-20261130-212556（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s9-pcie-20261130-212556/`）。

### 063 · 给 VL805 编入 USB 存储栈 · `21c9ba465086`

开启 xHCI PCI、USB storage/UAS、SCSI 和 SD 块设备支持。 **为什么** 枚举到 PCI xHCI 只证明 PCIe 可用，USB 设备到 Linux 块设备还有多层。 **收益** 可以依次查 xHCI、480/5000 Mb/s root hub、USB 存储和块设备读回。

- **源码入口** `arch/riscv/configs/visionsix2_min_defconfig`。
- **读法与验证** 从 endpoint 的 PCI driver 链接确认 xHCI，再找其根集线器和下游设备。USB 块设备须从 sysfs 追溯到同一个 xHCI 才能用于数据验收。

### 064 · 修正 PCIe runtime PM 与卸载顺序 · `ffb19f6dbc09`

获取 PM 引用改用 `pm_runtime_resume_and_get` 并检查失败，remove 先 deinit host 再释放 PM。 **为什么** probe 上电失败时不应访问寄存器，拆总线时子设备仍可能访问 host。 **收益** 引用和 teardown 顺序更可控。验证需用开启 PM 的工件复查错误路径和解绑重绑。

- **源码入口** `drivers/pci/controller/plda/pcie-starsix.c`。
- **读法与验证** 跟 `resume_and_get` 的错误分支和 `plda_pcie_host_deinit` 的位置。用 PM 开启工件分别试成功绑定、上电失败和解绑重绑，每项记录自己的结果。
- **已有记录** 原配置构建 · s20-usb（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/s20-usb/`）、原配置 RAM · s20-usb-20261130-212621（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s20-usb-20261130-212621/`）。

### 065 · 加入共享媒体 PMU 支持 · `701c250f8cfb`

扩展 `jh71xx-pmu` 及 binding，加入 ZM7110 电源域 ID 和 AON syscon 匹配。 **为什么** ISP、VOUT 等有电源域依赖，启时钟之前就可能需要上电。 **收益** 多个媒体消费者复用同一 genpd 控制器，域的生命周期由框架统一管理。

- **源码入口** `drivers/pmdomain/starfive/jh71xx-pmu.c`、`include/dt-bindings/power/starsix,zm7110-pmu.h`。
- **读法与验证** 在 PMU 匹配表与 power ID 头文件对照 ISP、VOUT 的域编号。再核对 073、076 的 `power-domains` 是否引用同一个 PMU 并选择正确域。

### 066 · 实现 ISP 域时钟 provider · `33ea56a5e2a1`

引入 ISPCRG binding 与时钟实现，包含命名父时钟和 probe 期间的 PM 获取。 **为什么** 摄像数据前端需要本域时钟，初始化时还需寄存器可访问。 **收益** 时钟域与摄像头数据路径可以独立检查，后续只接选定输入。

- **源码入口** `drivers/clk/starsix/clk-starsix-zm7110-isp.c`。
- **读法与验证** 查看 ISP probe 在取得电源状态之后如何注册 clocks。沿命名父时钟查到 071–073，最后对照 080 的失败回收。

### 067 · 实现 VOUT 域时钟 provider · `6adf313ceed2`

引入 VOUTCRG binding 与显示域时钟实现。 **为什么** 显示的 AXI、核心及像素时钟具有自己的拓扑和速率需求。 **收益** 显示消费者可引用合适的输出，ISP 和 VOUT 可各自检查上电后是否注册。

- **源码入口** `drivers/clk/starsix/clk-starsix-zm7110-vout.c`。
- **读法与验证** 看 VOUT 的像素参考如何进入驱动中声明的父选择。比较 076 的引用与 081 的 PM 错误回收，像素输出另到 145–147 验证。

### 068 · 把 ISP 实现接到构建系统 · `0357efa15607`

增添 ISP Kconfig 项和 Makefile 对象。 **为什么** 066 落了源文件，内核构建还需要明确选择它的入口。 **收益** 可以单独启用、编译和定位 ISP provider，配置生效可从对象和符号核对。

- **源码入口** `drivers/clk/starsix/Kconfig`、`drivers/clk/starsix/Makefile`。
- **读法与验证** 从 `CLK_STARSIX_ZM7110_ISP` 的 Kconfig 跟到 Makefile 对象，区分“源码已加”“可选构建”和 078 的“板配置已选”。

### 069 · 把 VOUT 实现接到构建系统 · `0c7f3b373177`

增加 VOUT 专用 Kconfig 选项和对象规则。 **为什么** 显示域有独立启用时机，避免只为 ISP 构建就拖入 VOUT。 **收益** 可对两域独立做构建与 probe 对照。

- **源码入口** `drivers/clk/starsix/Kconfig`、`drivers/clk/starsix/Makefile`。
- **读法与验证** 对照 VOUT Kconfig/Makefile 的对象映射与 079 的 defconfig。根据最终配置与链接对象判断时钟 provider 是否可参与 probe。

### 070 · 实例化共享媒体电源控制器 · `1f079dddc6c9`

在 DTSI 加入 PMU MMIO、IRQ 和电源域 provider 节点。 **为什么** 065 提供了实现，消费端的 `power-domains` 需要真实 phandle 和域 ID。 **收益** 在启用 ISP/VOUT 之前可检查两域是否引用同一个 PMU 实例。

- **源码入口** `arch/riscv/boot/dts/starsix/zm7110.dtsi`。
- **读法与验证** 核对 PMU 地址、IRQ 111 与 `#power-domain-cells`。随后从 ISP、VOUT 的 DT 引用回到该节点，再检查 provider 实板绑定。

### 071 · 声明 ISP DVP 时钟输入 · `70ba0f85fe48`

在 SoC 层增加名为 `dvp_clk` 的 fixed-clock 节点骨架。 **为什么** ISPCRG 要引用外部参考源，但 SoC 描述无法替板子决定数值。 **收益** 把输入的存在与板级数值分开，能在时钟树审查时追到来源。

- **源码入口** `arch/riscv/boot/dts/starsix/zm7110.dtsi`。
- **读法与验证** 在 SoC DTSI 找 `dvp_clk` 节点骨架。对照 072 才加入的板级属性，检查最终 DTB 如何把两段合起来。

### 072 · 给 DVP 参考填 74.25 MHz · `b255019084bc`

在 v1.3B DTS 为 `dvp_clk` 填 `74250000`。 **为什么** 只写 phandle 和节点名不足以计算下游时钟速率。 **收益** 可在 DTB 里核对该输入，并将参考速率检查放在 ISP 功能测量之前。

- **源码入口** `arch/riscv/boot/dts/starsix/zm7110-starsix-visionsix-2-v1.3b.dts`。
- **读法与验证** 从最终 DTB 读 `dvp_clk` 的 `clock-frequency` 为 74250000，再验证 073 的 ISPCRG 确实引用它。

### 073 · 接上 ISP clock domain · `295b68e299dc`

DTSI 加入 ISPCRG 的父时钟、PMU 域及导出接口。 **为什么** provider 必须拿到已定义的板级参考和电源资源才有条件工作。 **收益** 启动时可单独查 ISPCRG 是否绑定，摄像头输入测试留在对应消费者阶段。

- **源码入口** `arch/riscv/boot/dts/starsix/zm7110.dtsi`。
- **读法与验证** 检查 ISPCRG 的各父源与 PMU 域编号。绑定成功时可记录 runtime 状态，实际 DVP 采样需要后续输入设备。

### 074 · 声明 HDMI 像素参考源 · `2cef37fd0a8c`

在 SoC 层加入 `hdmitx0_pixelclk` 的 fixed-clock 节点骨架。 **为什么** VOUT 的像素路径需要一个可追踪的外部参考。 **收益** 将引用关系进 DT，板型可用自己的频率覆盖。

- **源码入口** `arch/riscv/boot/dts/starsix/zm7110.dtsi`。
- **读法与验证** 找到 `hdmitx0_pixelclk` 的声明，追到 VOUT 父时钟。和 071 对照，观察同一种 DTS 分层如何复用到另一媒体域。

### 075 · 给 HDMI 参考填 297 MHz · `523c9462ef10`

在 v1.3B DTS 设置 `297000000`。 **为什么** 这是 VOUT 参考输入，实际显示模式仍需后续配置链路。 **收益** 可在编译后的 DTB 核对 VOUT 父频率，把参考源问题与 HDMI 模式选择分开。

- **源码入口** `arch/riscv/boot/dts/starsix/zm7110-starsix-visionsix-2-v1.3b.dts`。
- **读法与验证** 在编译产物对照 297000000 与 VOUT 的父引用。未来实际模式不符时，再查具体的像素时钟选择、分频和 EDID。

### 076 · 接上 VOUT clock domain · `65d0e1b9569a`

描述 VOUTCRG 与 SYSCRG、板级像素参考和 PMU 的关联。 **为什么** VOUT 自身要先上电并拿到父源，DC8200、HDMI 才有资源。 **收益** 资源图先闭合，能在显示驱动出现前检查 VOUT provider。

- **源码入口** `arch/riscv/boot/dts/starsix/zm7110.dtsi`。
- **读法与验证** 对照 VOUTCRG 的 clock、reset 与 power-domain 引用，确认上游 PMU 和板级像素源闭合。DRM connector 另在 S22 检查。

### 077 · 启用 PM 与共享 PMU · `39e515b437ef`

配置打开 `CONFIG_PM` 和 `CONFIG_JH71XX_PMU`。 **为什么** DT 里的电源依赖要由 Linux 通用电源域框架落实。 **收益** 后续时钟域能请求供电，早先因 PM 关闭而被绕过的路径也可进入测试。

- **源码入口** `arch/riscv/configs/visionsix2_min_defconfig`。
- **读法与验证** 检查实际 `.config` 中 `PM=y` 和 `JH71XX_PMU=y`。启用前后的正常启动只能说明正常路径，错误分支需要有独立触发。

### 078 · 内建 ISP 时钟支持 · `037e9c76d4c0`

开启 `CLK_STARSIX_ZM7110_ISP`。 **为什么** ISP 的 binding、驱动、PMU 和参考频率已具备，可正式探测。 **收益** 能记录 ISP provider 绑定和运行时状态，为故障对照留直接证据。

- **源码入口** `arch/riscv/configs/visionsix2_min_defconfig`。
- **读法与验证** 确认 ISP provider 的驱动链接和对应 clock controller 的 runtime 状态。把该结果定位到 ISP 资源层，而实际采集另看摄像任务。

### 079 · 内建 VOUT 时钟支持 · `bf8513e56a55`

开启 `CLK_STARSIX_ZM7110_VOUT`。 **为什么** VOUT 的资源链此时齐备，可与 ISP 一起独立于 HDMI 探测。 **收益** 让后续的显示控制器问题从明确可用的 provider 起步。

- **源码入口** `arch/riscv/configs/visionsix2_min_defconfig`。
- **读法与验证** 在同一工件检查 VOUT 节点绑定与 runtime 状态，再保留 ISP 的同类记录。两个节点共享 PMU，仍可各自定位时钟 probe。
- **已有记录** 原配置构建 · media-pre（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/media-pre/`）、原配置 RAM · media-pre-20261130-213237（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/media-pre-20261130-213237/`）。

### 080 · 补 ISP probe 的 PM 失败回收 · `705d28dbdb06`

改用 `pm_runtime_resume_and_get`，失败时禁用 probe 刚开启的 runtime PM。 **为什么** 上电失败要返回原错误并恢复 PM bookkeeping，避免留下引用或已启用状态。 **收益** 后续 probe 可以从干净状态重试。普通绑定通过只覆盖正常路径。

- **源码入口** `drivers/clk/starsix/clk-starsix-zm7110-isp.c`。
- **读法与验证** 沿 `pm_runtime_enable` 后的失败返回读一遍，比较旧 `get_sync` 与新 `resume_and_get`。故障注入应检查没有继续注册 clock、PM 已撤销且可重试。
- **已有记录** 原配置构建 · s14-isp（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/s14-isp/`）、原配置 RAM · s14-isp-20261130-213303（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s14-isp-20261130-213303/`）。

### 081 · 补 VOUT probe 的 PM 失败回收 · `f31f1a798de9`

保留已有的 `pm_runtime_resume_and_get`，补失败分支的 `pm_runtime_disable`。 **为什么** 该 API 处理获取引用失败，调用方仍须撤销自己开启的 runtime PM。 **收益** 与 ISP 一样留下明确的失败边界，也能看出两个补丁为什么不同。

- **源码入口** `drivers/clk/starsix/clk-starsix-zm7110-vout.c`。
- **读法与验证** 比较 VOUT 在父版本已经调用的 helper，找到新增 `pm_runtime_disable`。以故障复测证明启用/禁用对称，避免把普通启动当作此分支证据。
- **已有记录** 原配置构建 · s15-vout（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/s15-vout/`）、原配置 RAM · s15-vout-20261130-213328（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s15-vout-20261130-213328/`）。


**检查点复盘。** 实板先看到 STG 绑定，再看到 VL805 `1106:3483` 以 5.0 GT/s ×1 枚举，随后 xHCI 注册 root hub。对应检查点未出现 USB 存储块设备。ISP/VOUT 的正常绑定与 DTB 频率均有记录，PM 错误分支需要专门触发。 [时钟依赖审核及日志](visionsix2-soc-atomic-stage-index.md#时钟依赖审核)

## 板上设备

**082–115 · S11/S12、S16–S19、S31/S33**。这一段练习三种验证。LED 用读回检查控制状态。看门狗和 RTC 要等到可观测的事件。TRNG、温度和 NOR 要从用户接口拿数据，有条件时再验证资源释放和重绑。

### 082 · 定义 AON pinctrl binding · `6715a2e9c708`

新增 AON 域的 pinctrl、GPIO 和中断接口描述。 **为什么** AON bank 与系统 GPIO 都进同一框架，但硬件实例及资源不同。 **收益** 板级 LED 可明确选择 AON 的线，避免混用两个 bank 的序号。

- **源码入口** `Documentation/devicetree/bindings/pinctrl/starsix,zm7110-aon-pinctrl.yaml`。
- **读法与验证** 在 binding 对照 system 与 AON 的 compatible 和 GPIO/IRQ cells。LED 的 GPIO phandle 必须指向 084 出现的 AON 实例。

### 083 · 实现 AON GPIO provider · `96e7f4cb2315`

在已有共用 pinctrl 实现上加入 AON 实例。 **为什么** 低号 AON pad 需要由正确寄存器区和 GPIO 实例管理。 **收益** 复用方向、pinmux 和中断操作，同时能独立检查四条 GPIO 是否注册。

- **源码入口** `drivers/pinctrl/starsix/pinctrl-starsix-zm7110-aon.c`。
- **读法与验证** 看 AON 实例与共用 pinctrl 的接口交会点。板测记录 `17020000.pinctrl` 绑定以及注册的 GPIO 数量。

### 084 · 把 AON IOMUX 接到 DT · `c82517dc28a2`

在 DTSI 指定 AON GPIO MMIO、IRQ 85 与 AONCRG IOMUX reset，声明 GPIO/IRQ provider。 **为什么** 驱动要在匹配到实际节点后才能让消费者拿到 GPIO descriptor。 **收益** 后续板级 LED 只需引用 `&aongpio` 和偏移，复位依赖也能明确追查。

- **源码入口** `arch/riscv/boot/dts/starsix/zm7110.dtsi`。
- **读法与验证** 核对 AON IOMUX reset 的 provider、IRQ 85 和 GPIO 描述符单元。借 085 验证 GPIO 消费者解析到这个节点。
- **已有记录** 原配置构建 · s11-aon-gpio（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/s11-aon-gpio/`）、原配置 RAM · s11-aon-gpio-20261201-072312（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s11-aon-gpio-20261201-072312/`）、原配置 RAM · s11-aon-gpio-20261201-072716（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s11-aon-gpio-20261201-072716/`）。

### 085 · 描述板载状态灯 · `6c35e48ef55d`

将 LED 接到 AON offset 3、有效高，默认关闭。 **为什么** LED 的电气极性和上电显示策略是板级选择。 **收益** sysfs 可提供稳定的 0/1 起点，验证时可区分默认状态与后续写入。

- **源码入口** `arch/riscv/boot/dts/starsix/zm7110-starsix-visionsix-2-v1.3b.dts`。
- **读法与验证** 跟 `gpio-leds` 到 AON offset 3 和有效高逻辑，比较默认 off 与亮度写入行为。要证明物理灯亮需同时观察板上状态。

### 086 · 在最小配置编入 GPIO LED · `c55da85512c9`

启用 LED core、class 与 `LEDS_GPIO`。 **为什么** DTS 中的 `gpio-leds` 需要实际驱动，才能转成 brightness 接口。 **收益** 实板可写并读回 1/0。提交题名提到 trigger，实际生成配置关闭 `LEDS_TRIGGERS`，本检查点只支持亮度读回。

- **源码入口** `arch/riscv/configs/visionsix2_min_defconfig`。
- **读法与验证** 查实际配置的 LED class、GPIO 驱动及 `LEDS_TRIGGERS`。板测已有 brightness 1/0 的读回，trigger 文件与实际闪烁可另测。
- **已有记录** 原配置构建 · s12-led（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/s12-led/`）、原配置 RAM · s12-led-20261201-072339（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s12-led-20261201-072339/`）。

### 087 · 定义 watchdog 的 DT 资源 · `2f88d08e494f`

引入 ZM7110 watchdog binding，描述 `apb`、`core` 时钟和复位。 **为什么** APB 寄存器访问与倒计时计频各有依赖。 **收益** 能检查节点是否具备访问和正确计算超时的前提。

- **源码入口** `Documentation/devicetree/bindings/watchdog/starsix,zm7110-wdt.yaml`。
- **读法与验证** 在 schema 核对 APB/core 时钟名和两条 reset，随后与 089 的节点按位置配对。它们分别关系到寄存器访问与计数。

### 088 · 加入 Starsix watchdog 驱动 · `cd47eda475d7`

实现 watchdog 框架的启动、停止、喂狗及 PM 管理。 **为什么** 需要把硬件计数器转化为统一的超时与喂狗接口。 **收益** 用户态可用 `/dev/watchdog0` 触发严格的“停止喂狗 → 复位”测试。

- **源码入口** `drivers/watchdog/starsix-wdt.c`。
- **读法与验证** 读 watchdog ops，把 start、ping 与停止操作分开。试验记录识别、启动、停止喂狗后的超时和新的 U-Boot 提示符。

### 089 · 实例化 SYS watchdog · `9729e6151a87`

向 DTSI 放入控制器地址及 SYSCRG 的 APB/core 两路时钟和复位。 **为什么** 驱动需要与实际计数器和 bus 对接。 **收益** 可以从 `watchdog0` 的父设备追到具体 SoC 节点。

- **源码入口** `arch/riscv/boot/dts/starsix/zm7110.dtsi`。
- **读法与验证** 从 `watchdog@13070000` 找两路时钟复位，确认来自 SYSCRG。可用 `watchdog0` 的设备父路径证明运行的是这套硬件。

### 090 · 定义 RTC 日历 binding · `8481a85eaba1`

描述 RTC 日历/总线时钟、复位以及三个命名中断。 **为什么** 分辨日历访问、时间脉冲与 alarm IRQ 能避免拿错中断。 **收益** DTS 可按名称与驱动核对，板测能追到真正的告警事件。

- **源码入口** `Documentation/devicetree/bindings/rtc/starsix,zm7110-rtc.yaml`。
- **读法与验证** 把毫秒脉冲、秒脉冲和 `rtc` 事件按 IRQ 名区分。读 091 的中断申请处，找闹钟真正使用哪一项。

### 091 · 实现 RTC 时间与闹钟驱动 · `24968f541fb1`

加入 calendar 读写、初始化、alarm 和 IRQ 处理。 **为什么** 用户态要通过 RTC class 访问硬件日历，还需要可等待的事件。 **收益** 可以把走时、闹钟到期和系统唤醒分别设计实验，先证明核心路径。

- **源码入口** `drivers/rtc/rtc-starsix.c`。
- **读法与验证** 从 `rtc_class_ops` 追时间读取、设置 alarm 和中断回调。先以两次 epoch 差验证走时，再用字符设备事件和 IRQ 增量验证 alarm。

### 092 · 把 RTC 接到 AONCRG · `e1e2e78e7f0a`

在 RTC 节点命名 `pclk`、`cal_clk`、三路 reset 和三路 IRQ。 **为什么** RTC 同时涉及总线访问、日历计频和域内复位。 **收益** 最终 DTB 能从 RTC 追到 AON 资源，闹钟测试可匹配对应 IRQ。

- **源码入口** `arch/riscv/boot/dts/starsix/zm7110.dtsi`。
- **读法与验证** 对照命名时钟和 reset 数量，区分 RTC 的总线与日历路径。板测按 `17040000.rtc` 确认设备身份并取 IRQ 行。

### 093 · 开启 watchdog 验证配置 · `2783187ebadc`

启用 watchdog 和 sysfs，并移除对 POSIX timers 的显式禁用。 **为什么** 需要让测试读取 watchdog 状态并喂狗，定时能力也应看生成配置。 **收益** 可记录 `active`、停止喂狗及超时后的固件日志，区别于普通 reboot。

- **源码入口** `arch/riscv/configs/visionsix2_min_defconfig`。
- **读法与验证** 在 `.config` 核对 watchdog 和 sysfs；板上确认 `active` 后停止喂狗。保留超时前后串口，用返回固件作为边界。
- **已有记录** 原配置构建 · s16-watchdog（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/s16-watchdog/`）、原配置 RAM · s16-watchdog-20261201-072537（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s16-watchdog-20261201-072537/`）、原配置 RAM · s16-watchdog-20261201-072743（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s16-watchdog-20261201-072743/`）。

### 094 · 开启 RTC class 与驱动 · `46889728f3d7`

启用 `RTC_DRV_STARSIX`，配置关闭开机从 RTC 校系统时钟及反向自动同步。 **为什么** 初次 bring-up 应分别观察硬件日历和系统时间，避免自动同步干扰判断。 **收益** 能独立核对 `rtc0` 走时与 alarm，时间策略留到后续。

- **源码入口** `arch/riscv/configs/visionsix2_min_defconfig`。
- **读法与验证** 核对 `RTC_HCTOSYS`、`RTC_SYSTOHC` 与驱动状态。验收时读 RTC 自己的 epoch，设置相对闹钟并检查 `/dev/rtc0`。
- **已有记录** 原配置构建 · s17-rtc（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/s17-rtc/`）、原配置 RAM · s17-rtc-20261201-072408（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s17-rtc-20261201-072408/`）、原配置 RAM · s17-rtc-20261201-201209（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s17-rtc-20261201-201209/`）。

### 095 · 加入 pinfunc 信号常量 · `a16bcf78d8e8`

引入 `zm7110-pinfunc.h` 的输入、输出和方向选择符号。 **为什么** SPI 等 pad 可复用，裸常数难以看出 signal route。 **收益** 板级管脚选择可读，复用到后续 HDMI 与 PWMDAC 也方便核对。

- **源码入口** `arch/riscv/boot/dts/starsix/zm7110-pinfunc.h`。
- **读法与验证** 对照一组 SPI0 的输入选择、输出选择与输出使能宏。97 的实际 pinmux 展开后，应能从宏名追到 MOSI 和 MISO 走向。

### 096 · 补 PL022 的 AMBA/reset 路径 · `6df9f5d1fbb7`

在 Starsix 选择 `ARM_AMBA`，并对 ZM7110 显式持有共享 deasserted reset。 **为什么** 强制 PrimeCell ID 会跳过 AMBA 读 ID 时的复位处理，probe 可能在尚未解复位的控制器上访问寄存器。 **收益** PL022 在访问硬件前有明确复位所有权，平台判断限制改动范围。

- **源码入口** `drivers/spi/spi-pl022.c`、`arch/riscv/Kconfig.socs`。
- **读法与验证** 在 `pl022_probe` 中找 ZM7110 平台判断与 optional shared reset 获取，确认发生在控制器访问前。当前工件能注册并显示 PrimeCell ID。

### 097 · 接通板级 SPI0 的控制器和引脚 · `40ab2e5ddc9a`

增加 S18 DTSI，列出 PrimeCell ID、时钟、复位及 MOSI/MISO/SCK/片选。 **为什么** 控制器绑定只需要 SoC 资源，实际接口还需要正确的 pad 输入输出。 **收益** 能验证 `spi0` 注册，有外部回环夹具时可再验证传输。生产 DT 保留控制器线路。

- **源码入口** `arch/riscv/boot/dts/starsix/zm7110-s18-spi.dtsi`、`arch/riscv/boot/dts/starsix/zm7110-starsix-visionsix-2-v1.3b.dts`。
- **读法与验证** 从板级 include 打开专用 DTSI，分别核对 PrimeCell ID、片选和四路管脚。用 SPI master sysfs 验控制器，夹具连接时再验回环。

### 098 · 编入 PL022 master · `8b0f6dbbc8ae`

开启 SPI 和 PL022。 **为什么** 设备节点具备资源后要有 AMBA controller 驱动接管。 **收益** 当前工件可检查 ID `00041022` 和 master 注册，作为外部线路测试的入口。

- **源码入口** `arch/riscv/configs/visionsix2_min_defconfig`。
- **读法与验证** 检查 `SPI_PL022` 与 096 带来的 AMBA 配置。启动后核对同一控制器地址、`00041022` 与 SPI master 注册。
- **已有记录** 原配置构建 · s18-spi（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/s18-spi/`）、原配置 RAM · s18-spi-20261130-225411（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s18-spi-20261130-225411/`）。

### 099 · 增加 Cadence QSPI 的 ZM7110 binding · `3c20d5bce71a`

在通用 schema 接受 Starsix compatible 及接口资源。 **为什么** 板载 NOR 使用 Cadence 控制器，需要声明本平台不同的时钟和复位。 **收益** 可同其他平台共用 schema 与驱动，并保留平台标识。

- **源码入口** `Documentation/devicetree/bindings/spi/cdns,qspi-nor.yaml`。
- **读法与验证** 核对既有 Cadence schema 对 ZM7110 compatible 与 `clock-names` 的要求。再用 101 的寄存器窗口和命名资源对照。

### 100 · 接入 ZM7110 Cadence QSPI 支持 · `2f36b9e83a10`

在通用驱动添加对应 match data 和硬件 quirk，包括关闭 DAC direct-access 模式。 **为什么** 同一 IP 在不同 SoC 的实现差异应由 match data 控制。 **收益** 继续复用 SPI mem 框架，用受支持的路径读 NOR。

- **源码入口** `drivers/spi/spi-cadence-quadspi.c`。
- **读法与验证** 在 match data 找到 ZM7110 与 `CQSPI_DISABLE_DAC_MODE` 的对应。实际读回用芯片枚举、只读样本和 IRQ 增量共同取证。

### 101 · 描述 SoC QSPI controller · `bfbde5d4d23f`

DTSI 声明控制器、数据映射窗口、时钟、复位和 IRQ，供板级选择。 **为什么** 驱动面对的是 controller 与数据资源，具体 flash 型号或速度来自板级节点。 **收益** 将控制器初始化与 flash 发现分开排查。

- **源码入口** `arch/riscv/boot/dts/starsix/zm7110.dtsi`。
- **读法与验证** 从 `qspi` 节点找控制窗口和数据窗口，再验证板级 NOR 引用该控制器。协议、时序与介质配置在 102。

### 102 · 把 v1.3B 板载 NOR 接到 CS0 · `9cc52fc207cc`

启用 QSPI 并添加 `jedec,spi-nor`、时序与 1-1-1 总线配置。 **为什么** 先用基础传输模式识别并读回芯片，分区边界需要单独的布局证据。 **收益** 能做只读验证，排查时避开启动介质写入和未知分区。

- **源码入口** `arch/riscv/boot/dts/starsix/zm7110-starsix-visionsix-2-v1.3b.dts`。
- **读法与验证** 核对 CS0、最高频率和双向单线宽配置。用 `/dev/mtd0ro` 比较两次只读样本，先确认 sysfs 父路径属于这个 NOR。

### 103 · 按名称获取 QSPI 时钟 · `cb716dbc145e`

有 `clock-names` 时，把 bulk clock 各槽绑定到 `ref`、`apb`、`ahb`。 **为什么** 要让频率与门控取自相应时钟，不能让多个逻辑槽混用匿名查找。 **收益** 可审核每条接口时钟的实际获取和启用，适用范围随后由 105 收紧。

- **源码入口** `drivers/spi/spi-cadence-quadspi.c`。
- **读法与验证** 在 `cqspi_probe` 比较 bulk clock 的三个 ID 与 DT 的 `clock-names`。检查 ref、APB、AHB 分别解析，而非只看 probe 返回值。

### 104 · 修正卸载与再次探测的顺序 · `668784f30f71`

保存 reset handle，在 remove 时让本线程完成子设备拆卸事务，再关闭 controller、复位和释放 PM/时钟。 **为什么** SPI NOR 的拆卸可能仍需访问 controller，若提前禁止访问或关资源，下次 probe 会继承脏状态。 **收益** 给正常 I/O 与 remove 线程划清资源所处阶段。当前生产检查点有只读证据，解绑重绑仍需专门验证。

- **源码入口** `drivers/spi/spi-cadence-quadspi.c`。
- **读法与验证** 从 remove 线程标记跟到 SPI 子设备拆卸、PM 获取、controller disable 和复位。完整试验需要安全控制启动介质、解绑重绑并重读样本。

### 105 · 将 QSPI 特殊行为限定于 ZM7110 · `70067c821bca`

用平台标志约束命名时钟和 remove 生命周期。 **为什么** 通用 Cadence 驱动服务多种 SoC，共享文件不等于共享硬件约束。 **收益** 降低其他 SoC 因特殊卸载和资源获取规则而回归的范围。

- **源码入口** `drivers/spi/spi-cadence-quadspi.c`。
- **读法与验证** 比较 ZM7110 与其他 compatible 的分支，包括时钟名称和 teardown。回归要覆盖两类真实绑定对象，ZM7110 的 NOR 读回只覆盖其中一类。

### 106 · 编入 QSPI NOR 与保护策略 · `cce091db6e28`

启用 MTD、SPI NOR、Cadence QSPI 和保留写保护的选项。 **为什么** 控制器能初始化以后，仍需要 NOR 和 MTD 层暴露用户可读设备。 **收益** 可用只读 MTD 节点比较两次 4 KiB 样本和 IRQ 增量。

- **源码入口** `arch/riscv/configs/visionsix2_min_defconfig`。
- **读法与验证** 核对 `MTD_SPI_NOR_SWP_KEEP` 和 Cadence 控制器选项。板测用 MTD 类型、容量、只读样本一致和 IRQ 增量覆盖读路径。
- **已有记录** 原配置构建 · s19-qspi（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/s19-qspi/`）、原配置 RAM · s19-qspi-20261130-225511（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s19-qspi-20261130-225511/`）、原配置 RAM · s19-qspi-20261201-072816（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s19-qspi-20261201-072816/`）。

### 107 · 定义 TRNG binding · `fd471cdbed11`

加入硬件 RNG 节点及命名资源约束。 **为什么** 随机数引擎依赖安全总线资源，注册前要能核对与驱动的名称匹配。 **收益** 后续可以用 DT 检查时钟、复位、IRQ 的接入，缩小失败范围。

- **源码入口** `Documentation/devicetree/bindings/rng/starsix,zm7110-trng.yaml`。
- **读法与验证** 按 schema 检查 `hclk`、`ahb`、reset 和 IRQ，再与 110 的节点和 108 的 probe 获取对应。

### 108 · 实现 TRNG 数据通路 · `7f6bfe4b18c3`

将 ZM7110 随机数引擎接到 hwrng 框架，处理读数、中断与运行时 PM。 **为什么** 用户态应能通过统一设备读取，访问期间硬件也必须保持可用。 **收益** 可检查当前 provider，并在解绑/重绑后复测读取。

- **源码入口** `drivers/char/hw_random/zm7110-trng.c`。
- **读法与验证** 从 `hwrng` 注册追到读函数、中断与 PM 参照获取。板测确认 `rng_current`，再读两份小样本并在重绑后重复。

### 109 · 修复 hwrng 注册失败时的列表清理 · `61e0c8175825`

若 `set_current_rng` 在已入链后失败，撤掉该 RNG 的链表项。 **为什么** 调用者失败时会回收对象，留在链中的地址会成为悬挂条目。 **收益** 失败后可安全清理或重试。重复名字分支尚未入链，验证时应分别覆盖这两条路径。

- **源码入口** `drivers/char/hw_random/core.c`。
- **读法与验证** 查看 `list_add_tail` 后选择 RNG 的失败分支，再对照重复名称的提前返回。专门触发失败时应检查列表没有悬挂条目、重试可注册。

### 110 · 把 TRNG 接到 STG 安全总线 · `788327e89534`

为 TRNG 节点配置两路时钟、SEC_AHB reset 和 IRQ 30。 **为什么** 随机数控制器有独立中断，也与 SDMA 等共享安全域资源。 **收益** 可以用 DT 追踪跨设备依赖，解绑测试时知道哪根 reset 可能同时影响别的设备。

- **源码入口** `arch/riscv/boot/dts/starsix/zm7110.dtsi`。
- **读法与验证** 跟 `SEC_AHB` reset 到 STG provider，再与 121 的 SDMA 资源对照。运行验证时单列共享复位带来的潜在交叉影响。

### 111 · 定义温度传感器 binding · `4c4849925398`

为温度传感器规定资源和时钟/复位命名接口。 **为什么** 总线访问和测量逻辑是两套资源，需要确保选择正确。 **收益** DTS 与 hwmon 驱动可按名称对上，判别资源遗漏和数值问题。

- **源码入口** `Documentation/devicetree/bindings/hwmon/starsix,zm7110-temp.yaml`。
- **读法与验证** 查看 schema 示例的 `120e0000`，核对 sense/bus 两路 clock 和 reset 命名，再与 113 的实际节点交叉检查。

### 112 · 实现 hwmon 温度读数 · `d61de5641b39`

加入转换时序、硬件结果换算以及时钟/reset 资源清理。 **为什么** 原始值需换算成毫摄氏度，重复读与重绑也需重新建立资源状态。 **收益** 获得稳定的 `temp1_input` 验证入口，校准可作为独立实验。

- **源码入口** `drivers/hwmon/zm7110-temp.c`。
- **读法与验证** 追测量触发、结果换算为毫摄氏度及设备清理动作。板上重复读取和解绑重绑可验生命周期；精度要另有已知温度参照。

### 113 · 实例化片上传感器 · `39f7230b25e5`

在 DTSI 接入传感器的 `sense`、`bus` 时钟与复位。 **为什么** hwmon 驱动要拿到传感器核心和接口两套资源。 **收益** 能把 `hwmonX` 读值追溯到同一个 MMIO 设备，避免认错其他传感器。

- **源码入口** `arch/riscv/boot/dts/starsix/zm7110.dtsi`。
- **读法与验证** 将 hwmon 的设备路径回溯到 `120e0000.temperature-sensor`，检查 sense 与 bus 的索引顺序。动态 hwmon 编号可能变化。

### 114 · 把 TRNG 编进最小配置 · `e9cbcb10d9cf`

去掉 hwrng 框架的显式禁用，打开 `HW_RANDOM_ZM7110`。 **为什么** 节点与驱动已齐备，此步形成可运行的 `/dev/hwrng` 检查点。 **收益** 可验证非零且不同的样本，以及重绑后读回。样本检查只验证数据通路。

- **源码入口** `arch/riscv/configs/visionsix2_min_defconfig`。
- **读法与验证** 检查 hwrng 与 ZM7110 驱动均在最终配置，验 `rng_current` 和短样本读回。重绑前后以 provider 切换及重新读取为准。
- **已有记录** 原配置构建 · s31-trng（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/s31-trng/`）、原配置 RAM · s31-trng-20261201-072439（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s31-trng-20261201-072439/`）、原配置 RAM · s31-trng-20261201-201255（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s31-trng-20261201-201255/`）。

### 115 · 把温度传感器编进最小配置 · `f6277d03efa2`

去掉 hwmon 的显式禁用，打开 `SENSORS_ZM7110_TEMP`。 **为什么** 需要 hwmon class 与设备驱动都可用，sysfs 才会有测量值。 **收益** 可以观察目标设备的 hwmon 节点随解绑消失、随重绑恢复，并比较读数。

- **源码入口** `arch/riscv/configs/visionsix2_min_defconfig`。
- **读法与验证** 确认 hwmon 构建配置，解绑后查来自该 MMIO 节点的 hwmon 是否消失。重绑时重新按父路径找 `temp1_input`，避免依赖固定编号。
- **已有记录** 原配置构建 · s33-temp（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/s33-temp/`）、原配置 RAM · s33-temp-20261201-072506（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s33-temp-20261201-072506/`）、原配置 RAM · s33-temp-20261201-201846（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s33-temp-20261201-201846/`）。


**检查点复盘。** 实板已有 watchdog 超时回 U-Boot、RTC 读到 8 字节 alarm 事件且 IRQ 0→1、NOR 重复只读样本一致、TRNG 和温度重绑后恢复读回的记录。LED 为亮度读回，PL022 为当前控制器枚举。RTC 掉电保持、随机数熵质量、温度精度与 SPI 外部回环各有额外条件。 [S11–S19、S31、S33 对应实板证据](visionsix2-35-stage-revalidation-20261201.md)

## DMA密码引擎与CAN

**116–138 · S35/S30/S34**。DMA 的成功条件应先看数据，再看队列和释放后的可重复性。密码引擎是 SDMA 的下游使用者。CAN 可以用控制器硬件环回先验证控制器本体，再安排外部总线。

### 116 · 定义 AXI DMA binding · `b5f5027e8269`

为 ZM7110 AXI DMA 描述控制器资源与通道/请求配置。 **为什么** DMA 消费者需要把自己的请求号交给正确的 provider。 **收益** 在启用音频等下游之前可以审核 DMA specifier 和控制器能力。

- **源码入口** `Documentation/devicetree/bindings/dma/starsix,zm7110-axi-dma.yaml`。
- **读法与验证** 在 binding 看 AXI 通道与 DMA specifier 约束，再到 122 数实际节点的 cells。最后用 151 的 `dmas` 请求核对消费者引用。

### 117 · 完善 DW AXI DMA 生命周期 · `53c83230d038`

调整通道分配、PM 引用、终止和中断处理。 **为什么** DMA 可能在首笔传输能动，但第二次申请、错误终止或资源释放时留下状态。 **收益** 给多轮复制、并发排队与解绑重绑提供可对照的实现基础。

- **源码入口** `drivers/dma/dw-axi-dmac/dw-axi-dmac-platform.c`。
- **读法与验证** 跟通道 alloc/free、IRQ lock 和 terminate 路径，列出何时获取、释放 PM 引用。读 125–127 时对照这些操作落在哪个生命周期。

### 118 · 定义安全 DMA 的 PrimeCell 变体 · `270fe8b77b82`

扩展 `arm-pl08x.yaml`，描述 ZM7110 SDMA compatible 与配套接口。 **为什么** 它能借用 PL080 模型，安全总线时钟和复位仍有平台要求。 **收益** DT 同时保留通用驱动匹配所需信息与 ZM7110 专有身份。

- **源码入口** `Documentation/devicetree/bindings/dma/arm-pl08x.yaml`。
- **读法与验证** 在 PL08x schema 对照专用、PL080 和 PrimeCell compatible，查 121 的命名时钟和 reset。匹配后仍需真实搬运验证。

### 119 · 接入 ZM7110 secure DMA · `678f801403d2`

扩展 PL08x 的运行时生命周期、安全总线资源和受控的通道探测。 **为什么** 强制 PrimeCell ID 与 SEC_AHB 共用复位会改变访问前提，通道在用/活动状态也需要辨认。 **收益** SDMA 可在安全域资源有效时服务 DMAengine，并为后续密码引擎提供通道。

- **源码入口** `drivers/dma/amba-pl08x.c`。
- **读法与验证** 跟 AMBA probe 的共享 reset、AHB clock 及物理通道活动检查。先做一条确认可用的 SDMA memcpy，再逐通道记录硬件拒绝。

### 120 · 将 PL08x 特殊行为限于这颗 SoC · `311a36ca4519`

用 ZM7110 match 开关必需 AHB clock、共享 reset 和专用 PM/通道逻辑。 **为什么** 通用 PL08x 平台不能直接沿用 ZM7110 的共享复位和终止假设。 **收益** 缩小回归范围，SDMA 与 TRNG 共同使用 SEC_AHB 时也有明确的 reset 持有规则。

- **源码入口** `drivers/dma/amba-pl08x.c`。
- **读法与验证** 搜索 `is_zm7110`，追专用 PM、终止和 reset 分支。检查共用 SEC_AHB 时有无过早复位其他用户，平台回归应分两组。

### 121 · 在 DTSI 放入 SDMA 节点 · `983ae5ec5237`

描述 `16008000`、IRQ 29、PrimeCell 兼容、APB/AHB 时钟、共享复位与两格 DMA specifier。 **为什么** 密码引擎要通过 DT 找到真实的 TX/RX DMA provider。 **收益** 可以按 DMA 节点和中断追踪后续 crypto I/O，区分 SDMA 与另一套 AXI DMA。

- **源码入口** `arch/riscv/boot/dts/starsix/zm7110.dtsi`。
- **读法与验证** 从 `dma-controller@16008000` 核对 IRQ 29、两路时钟和两格 DMA specifier。然后追 130 的密码引擎 TX/RX 到此实例。

### 122 · 在 DTSI 放入 AXI DMA 节点 · `3c9ba5c7ed1b`

描述 `16050000`、IRQ 73、命名资源与 DMA provider。 **为什么** AXI DMA 是独立控制器，后续音频 request 不能指到 SDMA。 **收益** 可独立定位 DMAengine 通道及 IRQ，先跑复制再接实际外设。

- **源码入口** `arch/riscv/boot/dts/starsix/zm7110.dtsi`。
- **读法与验证** 定位 `dma-controller@16050000` 与 IRQ 73，和 SDMA 的节点并排比较。用 sysfs 父路径选出 AXI 通道再跑 dmatest。

### 123 · 编入 AXI DMA · `910d53ad10ef`

开启 DMAengine 设备支持与 `DW_AXI_DMAC`。 **为什么** DT 可以描述 DMA，但在驱动进入镜像前通道还不可申请。 **收益** 建立一个 AXI DMA 可运行的检查点，可先测内存到内存。

- **源码入口** `arch/riscv/configs/visionsix2_min_defconfig`。
- **读法与验证** 核实 `DW_AXI_DMAC=y`，确认控制器绑定与通道清单。第一轮用 memcpy 验证内容和完成状态，队列压力单独记录。

### 124 · 编入安全 DMA · `b61d7e99a3df`

开启 `AMBA_PL08X`。 **为什么** SDMA 节点和支持代码齐备后，仍需其 AMBA 驱动注册。 **收益** 允许独立做 SDMA 复制，并给后续 crypto 的 TX/RX 建立构建前提。

- **源码入口** `arch/riscv/configs/visionsix2_min_defconfig`。
- **读法与验证** 核对 `AMBA_PL08X`，并将搬运日志关联 `16008000`。保留成功的逻辑通道号和失败的物理 bank 范围。
- **已有记录** 验证构建 · s35-pre（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/s35-pre/`）、验证配置 RAM · s35-pre-20261130-215319（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s35-pre-20261130-215319/`）、验证配置 RAM · s35-pre-20261130-220019（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s35-pre-20261130-220019/`）、验证配置 RAM · s35-pre-20261130-220926（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s35-pre-20261130-220926/`）。

### 125 · 完成一次传输后启动下一描述符 · `02728867a880`

在 AXI DMA completion 中调用 `axi_chan_start_first_queued`。 **为什么** 标记当前 cookie 完成不会自动推进已排队的下一笔，单笔复制可能掩盖停队列。 **收益** 在连续传输中可确认整个队列推进。相同场景从多次失败变为 32/32 通过。

- **源码入口** `drivers/dma/dw-axi-dmac/dw-axi-dmac-platform.c`。
- **读法与验证** 看 `vchan_cookie_complete` 紧接的 `axi_chan_start_first_queued`。在同一物理控制器的同一 channel 上排多笔，再比较失败数和超时。
- **已有记录** 验证构建 · s35-queue（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/s35-queue/`）、验证配置 RAM · s35-queue-20261130-215346（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s35-queue-20261130-215346/`）、验证配置 RAM · s35-queue-20261130-220045（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s35-queue-20261130-220045/`）、验证配置 RAM · s35-queue-20261130-220229（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s35-queue-20261130-220229/`）。

### 126 · 卸载时保留 DMA channel 列表所有权 · `6b3d4270cd54`

移除驱动对 channel 节点的手工 `list_del`，遍历保留条目并停 tasklet。 **为什么** DMA 核心清理依赖可遍历的 channel 列表，过早删除会使其漏掉注册对象。 **收益** 解绑后能重新注册并完成传输。独立复现的旧 `-EEXIST` 与修复后的数据校验给出了前后对照。

- **源码入口** `drivers/dma/dw-axi-dmac/dw-axi-dmac-platform.c`。
- **读法与验证** 在 `dw_remove` 对比删除链表条目和仅停止 tasklet 的差异。观察 `AXI_UNBOUND`、重绑结果和重绑后同一组 memcpy。
- **已有记录** 验证构建 · s35-remove（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/s35-remove/`）、验证配置 RAM · s35-remove-20261130-215411（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s35-remove-20261130-215411/`）、验证配置 RAM · s35-remove-20261130-220110（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s35-remove-20261130-220110/`）。

### 127 · 按平台限定 DW AXI DMA 行为 · `da05a8ff212d`

增加 ZM7110 标记，约束 PM、IRQ 锁、队列及 remove 行为，并让新 memcpy 客户端重置方向。 **为什么** 同一控制器通道会换使用者，旧 slave 握手方向不能留给 memcpy。通用平台也有自己的生命周期。 **收益** 限定现有修复影响范围，复用通道时方向更可预测。其他平台仍要按实际工件回归。

- **源码入口** `drivers/dma/dw-axi-dmac/dw-axi-dmac-platform.c`。
- **读法与验证** 追专用标志何时由 compatible 设定，再查新通道的默认 `DMA_MEM_TO_MEM`。回归分 memcpy、slave 方向切换和其他 compatible。
- **已有记录** 验证构建 · s35-final（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/s35-final/`）、验证配置 RAM · s35-final-20261130-215254（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s35-final-20261130-215254/`）、验证配置 RAM · s35-final-20261130-220136（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s35-final-20261130-220136/`）。

### 128 · 定义密码引擎 binding · `4dabcbd69281`

增加 ZM7110 crypto 节点资源约定，包含命名 DMA 通道。 **为什么** crypto 引擎依赖寄存器、时钟复位及安全 DMA 三者匹配。 **收益** 可在算法注册前逐项核对 DT，DMA 申请失败时能追到真实 provider。

- **源码入口** `Documentation/devicetree/bindings/crypto/starsix,zm7110-crypto.yaml`。
- **读法与验证** 检查 binding 的时钟、IRQ 与 `dmas`/`dma-names` 数量。把 `tx`、`rx` 对到 130 的 SDMA 资源。

### 129 · 接入硬件 crypto engine · `1af0b5715813`

实现 AES、hash/HMAC、RSA 等算法的 Crypto API 路径，使用硬件与 TX/RX DMA。 **为什么** Linux 应用经通用 Crypto API 提交操作，平台驱动负责缓冲和寄存器。 **收益** 可以在内核按驱动名做已知答案测试，避免把软件实现的成功计到硬件上。

- **源码入口** `drivers/crypto/starsix/zm7110-cryp.c`、`drivers/crypto/starsix/zm7110-hash.c`。
- **读法与验证** 先读 crypto core 的 DMA 申请，再按 AES、hash、RSA 选择实现文件。验收按驱动名跑已知答案，记录算法结果与 DMA IRQ。

### 130 · 连接 crypto 与安全资源 · `fbabb2ce2a5a`

在 DTSI 加入引擎节点，关联时钟、复位、IRQ 和 SDMA TX/RX。 **为什么** 密码引擎自己的 IRQ 和 SDMA 的 IRQ 分属不同实例。 **收益** 能在失败时分别观察引擎状态和 DMA 是否实际搬运。

- **源码入口** `arch/riscv/boot/dts/starsix/zm7110.dtsi`。
- **读法与验证** 检查密码引擎自己的 IRQ 28，以及它的 DMA 控制器 IRQ 29。对照 KAT 开始与完成时计数归属，避免把两类中断混为一条。

### 131 · 内建硬件 crypto 驱动 · `28d2d141c8ba`

启用 Crypto API 与 `CRYPTO_DEV_ZM7110`。 **为什么** 资源与实现闭合后要将算法驱动编入镜像。 **收益** 可查看具体硬件算法注册，并对指定实现跑 KAT。

- **源码入口** `arch/riscv/configs/visionsix2_min_defconfig`。
- **读法与验证** 核对实际 `CRYPTO_DEV_ZM7110=y`，然后查算法注册名。KAT 选 Starsix 实例，以具体驱动和已知答案作为成功条件。

### 132 · 给硬件请求加运行时 PM 生命周期 · `51b3330be470`

请求前获取运行时资源，完成后标记活跃并 autosuspend，probe/remove 管理资源。 **为什么** 密码引擎空闲可挂起，处理请求期间必须保证寄存器、时钟与 DMA 资源可用。 **收益** 后续能分别验证挂起后首次请求和正常连续请求，错误路径可检查引用配对。

- **源码入口** `drivers/crypto/starsix/zm7110-aes.c`。
- **读法与验证** 从单次请求入口跟 `resume_and_get`，再去完成路径找 mark-last-busy 与 autosuspend。测试空闲、再唤醒和请求完成各有观测点。

### 133 · 将 hash 状态归到各自请求 · `eaa404ed3335`

用 `ahash_request_ctx(req)`，将当前请求显式传给 HMAC 和完成路径。 **为什么** 设备或 transform 上的共享指针可能被后来的请求覆盖，完成回调可能拿到错误对象。 **收益** 摘要和 completion 跟随原请求，适合用并发请求与不同已知答案检验隔离。

- **源码入口** `drivers/crypto/starsix/zm7110-hash.c`。
- **读法与验证** 跟 `ahash_request_ctx(req)` 和 completion 中使用的同一个 `req`。可用不同消息并发验证结果和 callback 归属，单次 KAT 作为基线。
- **已有记录** 验证构建 · s30-kat（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/s30-kat/`）、源码补丁 RAM · s30-kat-20261130-215207（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s30-kat-20261130-215207/`）。

### 134 · 定义 CAN controller binding · `99346525dff8`

新增节点 schema，约定 core clock、IRQ 和相应资源。 **为什么** 控制器内部位时序依赖正确的核心频率，IRQ 用于观察收发。 **收益** 能从 Linux 接口追到对应控制器及其时钟。

- **源码入口** `Documentation/devicetree/bindings/net/can/starsix,zm7110-can.yaml`。
- **读法与验证** 核对 CAN schema 的核心时钟名和中断，再看节点启用前的资源层。后续测试要将 bit timing 对到该时钟。

### 135 · 加入 IPMS CAN 控制器驱动 · `e149fd8c951c`

实现 SocketCAN 下的 IPMS CAN FD controller 接口，管理收发、中断和运行时 PM。 **为什么** 需要让 Linux 标准 CAN 网络接口操作硬件，并在 open/close 持有正确资源。 **收益** 可用标准 CAN 报文做控制器内部环回，然后覆盖外部收发。

- **源码入口** `drivers/net/can/ipms_canfd.c`。
- **读法与验证** 从 open、TX 和 IRQ/RX 路径读起，观察 PM 引用的获取与释放。发送后以接收的 ID、长度、数据和错误计数判断。

### 136 · 描述两路片上 CAN · `e7fa70c4a7ef`

在 DTSI 加入各自 MMIO、IRQ 和时钟复位，保留板级启用决定。 **为什么** 两套控制器资源需要独立识别，排查时不能只依赖 `can0` 名字。 **收益** 可以分别检查两个物理实例的绑定和收发。

- **源码入口** `arch/riscv/boot/dts/starsix/zm7110.dtsi`。
- **读法与验证** 在 DTSI 并排看 CAN0/1 两条地址和 IRQ，再回板级 DTS 看实际启用情况。记录 sysfs 父设备，避免把接口编号当成硬件身份。

### 137 · 在板级启用两个 CAN 实例 · `e27c1b13e1f5`

将 CAN0/1 标成 `okay`，适用于内部环回试验。 **为什么** 内部环回可在接收发器前检查逻辑、时钟和 IRQ。 **收益** 提供两路可以独立交叉验证的本地数据路径。

- **源码入口** `arch/riscv/boot/dts/starsix/zm7110-starsix-visionsix-2-v1.3b.dts`。
- **读法与验证** 比较两个 `status` 覆盖，并读提交里的内部环回说明。按各自控制器做收发，外部总线验证另加收发器与对端。

### 138 · 编入 SocketCAN 与 IPMS · `6376cf55ee8a`

开启 `CAN`、`CAN_RAW`、`CAN_DEV` 和 `CAN_IPMS`。 **为什么** 用户发帧、网络设备对象和控制器驱动各有自己的配置。 **收益** 具备从 CAN raw socket 经硬件控制器收发一帧的闭包。

- **源码入口** `arch/riscv/configs/visionsix2_min_defconfig`。
- **读法与验证** 确认 CAN raw socket 和 IPMS driver 配置均生效。测试时关 SocketCAN 软件环回，分别核对两路控制器回来的真实帧。
- **已有记录** 原配置构建 · s34-can（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/s34-can/`）、原配置 RAM · s34-can-20261201-073404（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s34-can-20261201-073404/`）、原配置 RAM · s34-can-20261201-074337（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s34-can-20261201-074337/`）。


**检查点复盘。** 125 的队列是传输推进问题，126 的解绑是资源所有权问题。实板按同一场景分别对照，修复后均为 32/32。SDMA 末端一个逻辑通道复制 4/4，部分物理 bank 仍报告地址拒绝。crypto 隔离夹具点名验证 16 个硬件驱动并观察 SDMA IRQ 增长。CAN 在关闭 SocketCAN 软件环回时，两路硬件内部环回各 10/10，外部收发器和 CAN FD 待测。 [DMA、crypto 与 CAN 原始记录入口](visionsix2-35-stage-revalidation-20261201.md)

## 显示GPU与音频

**139–151 · S22/S24/S25**。显示先验证扫描输出链。GPU 要证明固件真正启动并完成读回。音频从驱动、DMA 和声卡拓扑走到 PCM 完成。三者都可注册设备，但功能验收各有不同的可观察结果。

### 139 · 建立 DC8200 KMS 核心 · `1135c3adfd23`

引入 VeriSilicon DRM 核心、CRTC、plane、framebuffer、GEM 和控制器底层。 **为什么** 扫描输出先要能表达画面由哪些 plane 组成、如何取缓冲、何时送出一帧。 **收益** 可以先构建并审查 KMS 主干，HDMI、地址转换和压缩支持可独立诊断。

- **源码入口** `drivers/gpu/drm/verisilicon/vs_drv.c`、`drivers/gpu/drm/verisilicon/vs_dc_hw.c`。
- **读法与验证** 从 `vs_drv.c` 看组件如何组成 DRM device，再跟 CRTC/plane 进入 DC8200 硬件路径。主机先验核心可构建，实板要等 graph 连接。
- **已有记录** 验证构建 · s22-dc-core（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/s22-dc-core/`）。

### 140 · 加入可选的虚拟显示抓取 · `31f7cd9186f4`

引入虚拟 encoder/connector 和 debugfs 的帧输出。 **为什么** 显示控制器内部图像和最终外部链路是不同观察点。 **收益** 需要时可检查控制器输出内容，再沿着 HDMI 继续排查。该选项默认关闭。

- **源码入口** `drivers/gpu/drm/verisilicon/vs_virtual.c`。
- **读法与验证** 查看虚拟显示怎样分配 dump buffer 并创建 debugfs blob，记录格式和尺寸。实际需要这个 debug 组件启用后才能读抓取内容。

### 141 · 补显示控制器 MMU · `ec25befcf37c`

实现 DC 的地址转换与页表，接入可选构建。 **为什么** 控制器读的设备地址需映射到实际存放 framebuffer 的内存。 **收益** 可以在专门启用时检查映射与扫描，提高调试地址故障的可分辨性。

- **源码入口** `drivers/gpu/drm/verisilicon/vs_dc_mmu.c`。
- **读法与验证** 在 `vs_dc_mmu.c` 检查页表索引与映射项生成。可以用启用 MMU 的工件做地址映射和扫描对照。

### 142 · 补 framebuffer 解压 · `8c3a0fc29f56`

引入可选 DEC 支持，按 framebuffer modifier 配置压缩流。 **为什么** 内存中的压缩像素先要转换成扫描控制器能消费的像素。 **收益** 可单独启用并用对应格式验证，普通线性缓冲仍可作为对照。

- **源码入口** `drivers/gpu/drm/verisilicon/vs_dc_dec.c`。
- **读法与验证** 看 DEC 如何读取 framebuffer modifier 并选择解压流配置。用压缩与线性缓冲显示同一图样对比像素结果。

### 143 · 加入 Innosilicon HDMI TX · `ac6ec33fa9f0`

在 DRM 组合中实现 HDMI transmitter，接入连接器、模式处理、时钟与 DDC 等。 **为什么** DC 输出像素流还需要物理发送器与接收端协商。 **收益** 可分别验证 HDMI 组件绑定、HPD、EDID 和模式输出，隔离扫描端与发送端。

- **源码入口** `drivers/gpu/drm/verisilicon/inno_hdmi.c`。
- **读法与验证** 在 HDMI 源码区分 connector detect、DDC/EDID 和 mode set。接屏时分别保存连接状态、模式列表和实际画面。
- **已有记录** 验证构建 · s22-hdmi-tx（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/s22-hdmi-tx/`）。

### 144 · 先声明默认关闭的显示引擎 · `a6bfdfde2437`

在 SoC DTSI 描述 DC8200 与 HDMI 等资源，保留未启用状态。 **为什么** SoC 资源清单独立于板上的拓扑、电源与可用接口。 **收益** 设备树可先审核 MMIO、IRQ、时钟和电源域，避免未接全时过早探测。

- **源码入口** `arch/riscv/boot/dts/starsix/zm7110.dtsi`。
- **读法与验证** 检查显示资源、时钟、IRQ 和禁用状态，特别是 DC8200 到 VOUT 的依赖。反编译 DTB 验证 SoC 描述先合入。

### 145 · 接通 v1.3B 显示 pipeline · `81eac9eb6117`

在板级 DTS 启用相关节点，连 graph endpoint、DDC/CEC、HPD 和 HDMI 0.9 V/1.8 V supplies。 **为什么** DC 和 TX 各自能绑定仍需要传输路径和正确供电，才会建立整条 pipeline。 **收益** 可沿 graph 和 regulator 逐项实核；图连接正确后再查热插拔和 EDID。

- **源码入口** `arch/riscv/boot/dts/starsix/zm7110-starsix-visionsix-2-v1.3b.dts`。
- **读法与验证** 从显示 endpoint 双向追图，对照 HPD、DDC 和两条 regulator supply。连接器注册后以真实 hotplug、EDID、画面逐级取证。
- **已有记录** 验证构建 · s22-board-dt（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/s22-board-dt/`）。

### 146 · 编入 KMS 与 HDMI · `2d11b6e711cc`

打开 DRM、VeriSilicon、Innosilicon HDMI，设 CMA 为 32 MiB。 **为什么** 驱动组合需要编入内核，扫描缓冲还需相应内存分配能力。 **收益** 有独立的 KMS 工件可验连接器与模式，console 功能还可随后单独打开。

- **源码入口** `arch/riscv/configs/visionsix2_min_defconfig`。
- **读法与验证** 核对 DRM、VeriSilicon、HDMI 与 32 MiB CMA 配置，再查 `card0-HDMI-A-1`、`status` 与 EDID。
- **已有记录** 原配置构建 · s22-kms（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/s22-kms/`）、原配置 RAM · s22-kms-20261130-222245（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s22-kms-20261130-222245/`）。

### 147 · 加 framebuffer console 与终端基础 · `dc74c12c11dc`

开启 VT、fbdev emulation、fbcon、PTY、futex 和 tmpfs。 **为什么** KMS 有画面后，要运行 Linux 虚拟终端还需要 console 到 framebuffer 的映射及终端用户态能力。 **收益** 接上显示器后可验证 VT 显示与交互。当前生产工件只确认 DRM connector，现场无 EDID 和 `fb0`。

- **源码入口** `arch/riscv/configs/visionsix2_min_defconfig`。
- **读法与验证** 对比 KMS-only 与 fbcon 两套配置，沿 VT、fbdev emulation 到 `/dev/tty1`。实屏验收保存 `fb0`、已绑定的 vtconsole 及输入回显。
- **已有记录** 原配置构建 · s22-fbcon（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/s22-fbcon/`）、原配置 RAM · s22-fbcon-20261130-222312（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s22-fbcon-20261130-222312/`）。

### 148 · 调整 PowerVR 固件电源生命周期 · `1038752d5245`

按 GPU 节点与 BVNC 组合设置固件启动 flag，停止过程按 LAYOUT_MARS 与固件处理器类型选择 idle 检查。 **为什么** 某些布局的 Sidekick/SLC 已由固件断电，等待这些模块报告 idle 可能超时。 **收益** 让关停和恢复跟随硬件布局。隔离接入工件实际完成固件启动、Vulkan 读回与 PM 循环，生产 DTB 缺 GPU 节点。

- **源码入口** `drivers/gpu/drm/imagination/pvr_fw.c`、`drivers/gpu/drm/imagination/pvr_fw_startstop.c`。
- **读法与验证** 同时读 `pvr_fw.c` 的 BVNC 条件和 `pvr_fw_stop` 的 idle 检查。先证实工件 DT 有 GPU 节点、配置启用驱动，再看固件、读回、PM 恢复。
- **已有记录** 验证构建 · s24-pvr-config（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/s24-pvr-config/`）、验证构建 · s24-pvr-integration（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/s24-pvr-integration/`）、源码补丁 RAM · s24-pvr-integration-20261130-222800（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s24-pvr-integration-20261130-222800/`）、源码补丁 RAM · s24-pvr-integration-20261130-223111（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s24-pvr-integration-20261130-223111/`）。

### 149 · 支持每次 PCM open 单独申请 DMA · `f0fc3da2c8ab`

为 ASoC 通用 DMAengine PCM 增加可选 `PER_OPEN`，打开时申请、关闭或失败时释放，保留 DMA device 引用供缓冲使用。 **为什么** probe 时独占通道会使不播放时也持有资源，每次打开还要匹配原 DMA device。 **收益** 通道生命周期与流一致，原调用方沿用默认模式；可以用两轮 open/close 配合 DMA 计数验证。

- **源码入口** `sound/soc/soc-generic-dmaengine-pcm.c`、`include/sound/dmaengine_pcm.h`。
- **读法与验证** 把 PCM probe、open、close 与错误返回分开追，核对设备引用和 channel 生命周期。复测需覆盖成功打开、关闭与下一次打开。

### 150 · 实现 ZM7110 PWMDAC 播放适配 · `be317fb9a584`

扩展兼容匹配与 runtime PM 路径，在本平台使用 per-open PCM DMA。 **为什么** 音频流启动时需有时钟、复位与 TX DMA，停流后资源应可释放。 **收益** 能从 ALSA 流追到 AXI DMA，复用驱动同时保留平台专用顺序。

- **源码入口** `sound/soc/starfive/jh7110_pwmdac.c`、`Documentation/devicetree/bindings/sound/starfive,jh7110-pwmdac.yaml`。
- **读法与验证** 在 PWMDAC probe 中比较两个 compatible 的 PM 和 PCM 注册分支。板测记录播放前后资源和 PCM 状态，并和 149 对照通道申请时机。

### 151 · 接通整张 PWMDAC 声卡 · `42ebbeefea13`

描述 PWMDAC、AXI DMA TX request 22、GPIO33/34 左右输出和 simple-audio-card，并启用 ALSA/ASoC。 **为什么** 只有控制器驱动不足以形成 PCM 设备，还需要 CPU DAI 与 codec 端的板级拓扑。 **收益** 用户态可播放并验证 PCM 结束。DT 的 `linux,spdif-dit` 在这里用作声卡链路的一端，S27 外部 SPDIF 仍按独立阶段验收。

- **源码入口** `arch/riscv/boot/dts/starsix/zm7110-s25-pwmdac.dtsi`、`arch/riscv/boot/dts/starsix/zm7110.dtsi`。
- **读法与验证** 顺着 sound card 的 CPU DAI 找到 PWMDAC，再沿 `tx` 追 AXI DMA 22 与 GPIO33/34。用 ALSA 实际播放返回值、PCM 关闭和 DMA 日志验数字路径。
- **已有记录** 原配置构建 · s25-pwmdac（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/s25-pwmdac/`）、原配置 RAM · s25-pwmdac-20261201-073438（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s25-pwmdac-20261201-073438/`）、原配置 RAM · s25-pwmdac-20261201-074412（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s25-pwmdac-20261201-074412/`）。


**检查点复盘。** DC8200 和 HDMI 在现板都绑定，并注册 `card0-HDMI-A-1`。无显示器的运行只覆盖到连接器可见。PowerVR 隔离工件有固件、两次 4 KiB 回读和五轮 PM 证据。最终生产 PWMDAC 工件完成 48 kHz、16 位立体声样本播放并关闭 PCM，启停各有一条 AXI DMA `apb_regs not initialized`，模拟输出和报警根因仍属于额外边界。 [S22、S24、S25 证据入口](visionsix2-35-stage-revalidation-20261201.md)

## 三个案例的完整证据链

### UART0 从固件输出切换到 Linux

准备两个对照版本。004 使用 UART 节点里的固定 24 MHz，014 把该属性换成 SYSCRG 的两个命名时钟和两条复位。两个工件都维持单核，读取同一 UART0，使用同一回显 initramfs。第一轮以确认工件配对和回显基线为目标。

```sh
git show 61e900a72531 -- arch/riscv/boot/dts/starsix/zm7110.dtsi
git show 61e900a72531:drivers/clk/starsix/clk-starsix-zm7110-sys.c |
  rg -n 'UART0_CORE|UART0_APB'
```

1. 首启日志的 `Starting kernel ...` 来自 U-Boot。下一条有意义的 Linux 证据是 `legacy bootconsole [sbi0] enabled`，之后出现 `VISIONSIX2_INIT_REACHED`。这证明内核与第一个用户态程序能被观察。 SBI 首启日志（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/sbi-20261129-191110/boot.log`）
2. 对照固定时钟和接管版，找到同一个 `10000000.serial`。两份日志都记录 `ttyS0`、base baud 1500000 和 console enabled。SYSCRG 表里，`baudclk` 所引用的 UART0 core 时钟以 `OSC` 为父，`apb_pclk` 所引用的 UART0 APB 时钟以 `APB0` 为父。一个供波特率生成，一个供寄存器访问。两条 reset 也分别对应 APB 和 core。 固定时钟（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/fixed-20261129-230814/boot.log`） · 接管后启动（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/linux-clock-20261130-072059/boot.log`）
3. 用户态输出 `got: ATOMIC_LINUX_CLOCK_61e900a72531` 才是 RX 收到了主机字符、应用处理后再经 TX 返回的证据。若接管版只剩 SBI 输出，就对照加载的 DTB 和生成配置，从命名时钟、复位及驱动绑定查起。 接管版回显（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/linux-clock-20261130-072059/echo.log`）

### 缓存节点存在，但驱动没有绑定

026 的 defconfig 写入了 `CONFIG_STARSIX_CCACHE=y`。027 又调了中断拓扑。遇到这样的两层变化，先核对“代码被编入”这个更靠前的条件，再解释中断。

```sh
git show 5022d00f5978:drivers/cache/Kconfig |
  rg -n '^if CACHEMAINT_FOR_DMA|^config STARSIX_CCACHE|^endif #CACHEMAINT_FOR_DMA'
git show 1e66da1a1127 -- arch/riscv/boot/dts/starsix/zm7110.dtsi
```

1. 原检查点的 defconfig 有驱动选项，但生成配置缺 `CACHEMAINT_FOR_DMA`，因此该驱动没有编入。对照用同一 027 基础提交提前打开这一项。读配置时，按实际构建产物为准。 原配置（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/s2-cache/.config`） · 单行补丁（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/s2-cache-fix/source.patch`）
2. 原工件的 `readlink -f` 打印了待查的 `/sys/devices/platform/soc/2010000.cache-controller/driver` 路径。判断绑定时先用 `test -L` 确认它真是符号链接，再检查解析目标。修补工件的目标是 `/sys/bus/platform/drivers/starsix_ccache`。 原工件日志（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s2-cache-20261130-202307/provider.log`） · 补丁工件日志（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s2-cache-fix-20261130-212123/provider.log`）
3. 补丁工件的 `/proc/interrupts` 显示 PLIC 1、3、2 三条 `ccache_ecc`。这证明 IRQ 已注册，日志里的计数是 0。要验证 ECC 事件处理需另有受控触发。要验证 DMA 一致性则应检查实际数据内容。

### AXI DMA 的排队与解绑是两套实验

在相同的 AXI 控制器上分别比较“多份工作已排队”和“通道已拆掉、再注册”两种状态。控制器通过 sysfs 父级 `16050000.dma-controller` 确认，`dma2chan0` 是当次分配的名字。

| 观察 | 先读的代码 | 实板结论 |
| --- | --- | --- |
| 同一通道的连续任务都结束且内容一致 | 125 在完成当前 cookie 后调用 `axi_chan_start_first_queued`。 | 修复前的这轮复核有 6/32 失败。修复后 8 个线程各运行 4 次，合计 32/32 通过。 修复前（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s35-pre-20261130-220926/axi-memcpy.log`） · 修复后（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s35-queue-20261130-220045/axi-memcpy.log`） |
| 解绑后重绑，重新取得通道并再次复制 | 126 的 `dw_remove` 停止 tasklet，把 channel 链表留给 DMA core 清理。 | 125 上解绑成功，但重绑因通道同名报 `-EEXIST`。126 修复后，重绑并再次复制 32/32 通过。 失败的重绑（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s35-queue-20261130-220229/axi-rebind.log`） · 重绑后数据（本地 `out/linux-bsp-audit/atomic-checkpoints-20261129/board/s35-remove-20261130-220110/axi-rebound-memcpy.log`） |

如果单笔 memcpy 过了，接着问队列是否全部推进。如果队列过了，接着问卸载后资源是否能重新注册。看到通道名重现之后，仍要再搬运数据才能确认重新探测后的通道工作。

## 如何重做一个检查点

1. **取出最小对照。** 选一个能回答具体问题的边界。在学习工作树用 `git show 61e900a72531` 跟 UART0 的两个 clock 和两个 reset，再用 `git diff 4f9a51335dc4 61e900a72531 -- arch/riscv/boot/dts/starsix arch/riscv/configs` 看固定时钟版到真实资源版的变化。先猜测哪一层会最先失效，再和实板日志比较。
2. **构建并确认工件。** 用该提交自己的 defconfig，在独立输出目录构建 `Image` 和对应 DTB。固定时钟及接管版用 `visionsix2_min_defconfig`，首启用 `visionsix2_first_light_defconfig`。检查生成的 `.config`、`vmlinux` 符号和反编译后的 DTB。schema、`dtc`、Image 和板测分别记结果。 [首启工件与执行器](visionsix2-soc-atomic-stage-index.md#当前实板执行顺序)
3. **留一个能对照的板测信号。** 从现有 U-Boot 经 RAM 启动前，核对板型、Image/DTB/initramfs 的 SHA-256、传输长度和 CRC。每轮记 bootargs、预期、最后串口行及结果。第一次对照优先用唯一 UART 回显，第二次可挑 RTC alarm IRQ，再试 DMA 连续复制与解绑重绑，体会探测、功能、恢复三个不同边界。
4. **失败时回到上一个已经实板证明的工件。** 保留失败日志和两套工件。按当前阶段缩小变量。例如 TFTP 先失败，应先恢复 U-Boot 网络，再判断 Linux。RTC 能走时但闹钟无事件，应优先核对 alarm 设置与中断。复测可以从 RAM 换回已知正常的 Image 和 DTB，实验性的配置或源码变更可放在隔离工作树。

### 哪些提交值得上板

按依赖闭合的时机安排实板测试。普通外设通常把 binding、驱动、DTS 和配置作为一组，在它首次可运行时验收。独立的时钟、复位和电源域先验 provider，再在首个消费端验功能。遇到单独可复现的修复，用相同硬件、配置和探针跑修复前后。S35 的连续复制与解绑重绑就是两套这样的对照。逐提交保留 SHA 和构建证据，实板日志标明实际运行的工件。

### 阅读练习

- **UART0。** 在 014 的 diff 中圈出取代 `clock-frequency` 的字段。跟着 `ZM7110_SYSCLK_UART0_CORE` 和 `ZM7110_SYSCLK_UART0_APB` 找到 SYSCRG 驱动表，再对照串口日志中的控制台切换和唯一回显。由此判断“看到 SBI 打印”和“Linux 能双向使用 UART”分别需要什么。
- **缓存。** 对照 026 的 defconfig 和实际生成配置。在 027 的原工件与配置补丁工件中比对驱动绑定。可以看出“驱动没有编进去”和“驱动编进去了但中断描述错了”必须查不同证据。
- **DMA。** 先读 125 的 completion 路径，再读 126 的 remove 路径。用同一套板测的连续复制和解绑后复制结果回答两个问题：下一笔描述符由谁启动，通道列表由谁清理。

[阶段索引和检查点验收标准](visionsix2-soc-atomic-stage-index.md) · [35 阶段复验](visionsix2-35-stage-revalidation-20261201.md) · [芯片与板级参考入口](trm-index.md)

S10 用独立验证分支做 UART1 外部回环，S21 是显示前置的验证阶段。两者及其他没有生产提交的阶段，可通过 35 阶段表继续阅读。该次复验为 29 个阶段通过代表性检查，S23、S26–S29、S32 跳过。它与上面的 151 笔生产提交是两种不同的计数。
