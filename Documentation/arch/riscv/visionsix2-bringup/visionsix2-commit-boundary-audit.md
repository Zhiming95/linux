# VisionSix2 首启拆分与分支提交边界审核

2026-11-28。审核对象为 Linux 子模块的本地历史。拆分只在新分支 `visionsix2-s1-split-20261128` 上进行，工作树在 `/home/user/code/.worktrees/visionsix2-s1-split-20261128`。

## S1 拆分

| 提交 | 到这一提交新增的能力 | Image 字节 | 验证边界 |
| --- | --- | ---: | --- |
| `5c11d3eb63f9` | Hart 1、内存、CPU 本地中断和固件 SBI 早期控制台。7 个文件，190 行新增，无新增驱动 | 1,207,380 | v1.3B 实板运行到 PID 1 自检标记 |
| `5599af2a7ed0` | SYSCRG、PLL、reset、system pinctrl 与基于 GPIO 的板级重启，继续用单核 SBI 控制台 | 1,307,860 | 交叉构建通过，实板待复位 |
| `ce93ee06d8c4` | 接入 UART0 的时钟和复位，启用四核 SMP，交付正式 UART0 控制台 | 1,469,788 | 交叉构建通过，DTB 与原 v2 S1 冻结 DTB 逐字节一致，实板待复位 |

首提以 `visionsix2_first_light_defconfig` 和 `zm7110-starsix-visionsix-2-v1.3b-first-light.dtb` 为入口。实板使用现有 U-Boot/OpenSBI 从 RAM 启动，bootargs 为 `earlycon=sbi keep_bootcon loglevel=7 printk.devkmsg=on`。Image、DTB、验证 initramfs 的板端 CRC32 分别为 `bcec5f90`、`c49e013e`、`060e6e5f`。串口在 0.158 秒收到 PID 1 自检标记 `VISIONSIX2_INIT_REACHED`。无正式 TTY 是该阶段的预期边界。自检继续调用固件重启时，OpenSBI 报 `pmic_ops: cannot read pmic power register`，未返回 U-Boot。第二个提交包含板级 GPIO 重启，用于验证正式的恢复路径。

原 S1 的驱动、正式板级 DTS 和生产 defconfig 已完整接回。后续 32 个原整合分支提交逐个移植到新分支，逐条比较稳定 patch ID 一致。新分支末尾为 `8a16aa658014`。对比原整合分支末尾，仅多出首启专用 DTS 和配置、DTB 构建项，以及既有 v2 S1 的阶段文档和 vendor-prefix 条目。构建与串口证据在 `out/bringup/visionsix2-s1-split/`。其余分支的历史审核不替代实板回归。

## 其他分支审核

按提交祖先对 59 个既有本地分支、54 个不同分支末端去重归类。2 个分支继承整合 S1，43 个继承独立链 S1，4 个继承早期细粒度 S1，剩下 10 个是备份、较早验收链和参考分支。重点核对生产、候选、验收三个用途的差异和同类大提交。

| 影响范围 | 证据 | 审核结论 |
| --- | --- | --- |
| 整合链、独立 v1/v2、旧验收和两条备份链 | `e74d14c83630`、`acbc6fad7777` 和 `15c878f7c5e4` 均在首提引入 UART、四核和完整 SYS provider。旧的 `visionsix2-bringup-finegrained` 等分支已把最小 DTS、时钟、复位、pinctrl、UART 和 SMP 分多次提交，例如 `bf2c7ae6a963`、`f5345ca58d4a`、`59aef042f052` | 首提偏大主要是部分历史整合所致，各分支不能一概而论 |
| 整合链 S09/S13/S20、旧顶层仓库指针及备份 | `a1cdde8f2c91` 16 文件、1,138 行新增，合并 STG、PCIe PHY/host、PCIe 下游 USB host 配置。较早指针上的 `09799f08cd3e` 有同样的组合。v2 已有 `f60d376b8026`、`f0d45a0a8ee7`、`86dca53ca82d` | 合理顺序为 STG provider → PCIe0 PHY/host → VL805 xHCI/存储。已有候选链可比对，候选验证结论须按其镜像引用 |
| 整合链 S14/S15 与较早指针 | `4fb902f0ff96` 和 `e2c1d9218146` 同时改 ISP、VOUT CRG、PMU 和板级资源。v2 的 `08c7dedcb3c4` 已单列 PMU provider | 按 ISP、VOUT 时钟、PMU、电源域消费者的实际依赖拆分。不要把 PMU probe 等同于显示或摄像头通过 |
| 整合链 S35 | `3526a08f07a3` 同时改 AXI DMA 与 PL08x SDMA。两个控制器有独立设备节点和验证路径。存在 `55a7519c0f98`（AXI）和 `a81c269abc5f`（SDMA）候选 | 拆成两个交付，各自保留资源闭包。DMA 生命周期修复跟对应控制器，dmatest 配置留在验证分支 |
| 整合链配置汇总 | `08b1bd1dba4f` 同时涉及网络、USB、PCIe、存储、cache 等配置 | 逐项确认属于 Kconfig 默认值整理还是阶段功能开关。后者应跟到各自阶段 |
| 细粒度及旧验收链 | `0533124f5e81` 同时启用 I2C5 和 PMIC，`731fd38d019c` 同时推进 GMAC0 与 NFS root，`c96ca1fe56f2` 把 PMIC 电源轨与 SWOUT 夹具合在同一提交。v2 已把 S5/S6/S7 生产增量拆开，并有独立验证树 `a224327ec252` | 继续用真实消费者依赖划边界。GMAC 链路与 NFS root 分别验收，验证夹具留在验收分支 |
| `master`、`temp` | `bc6de5923d14` 为 175 文件、28,728 行新增，`2deb824824a2` 为 180 文件、28,979 行新增，覆盖多种外设及共享驱动 | 适合作为源参考，不能作为按阶段交付或验收的历史 |

现有首提拆分到此为止，其余分支仅审核。子系统 Kconfig、绑定、驱动和首个消费者可能共同组成一次最小可验证交付。判定耦合依据是可独立验收的能力是否被合并，或生产提交是否混入验证设施。
