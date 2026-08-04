// SPDX-License-Identifier: GPL-2.0-only
/*
 * ARM CMSDK APB timer driver
 *
 * The "APB timer" is part of the Cortex-M System Design Kit (CMSDK) and is
 * documented in the Cortex-M System Design Kit Technical Reference Manual
 * (ARM DDI0479C).  It is a simple 32-bit down counter with a reload register
 * and a single interrupt.
 *
 * SoCs that already provide per-CPU clock event devices (for example RISC-V
 * cores with the SBI/Sstc timer) only need this block as an additional
 * free-running counter, so this driver registers the first available instance
 * as a clocksource and leaves the remaining instances alone.  The interrupt
 * and the reload behaviour are deliberately not used.
 */

#include <linux/bitops.h>
#include <linux/clk.h>
#include <linux/clocksource.h>
#include <linux/io.h>
#include <linux/kernel.h>
#include <linux/of.h>
#include <linux/of_address.h>

#define CMSDK_APB_TIMER_CTRL		0x00
#define CMSDK_APB_TIMER_CTRL_EN		BIT(0)
#define CMSDK_APB_TIMER_CTRL_SELEXTEN	BIT(1)
#define CMSDK_APB_TIMER_CTRL_SELEXTCLK	BIT(2)
#define CMSDK_APB_TIMER_CTRL_IRQEN	BIT(3)
#define CMSDK_APB_TIMER_VALUE		0x04
#define CMSDK_APB_TIMER_RELOAD		0x08
#define CMSDK_APB_TIMER_INTSTATUS	0x0c
#define CMSDK_APB_TIMER_INTSTATUS_IRQ	BIT(0)

/* Rating stays below the RISC-V arch clocksource so it is not picked by default. */
#define CMSDK_APB_TIMER_RATING		200

static bool cmsdk_apb_timer_registered __initdata;

static int __init cmsdk_apb_timer_of_register(struct device_node *np)
{
	void __iomem *base;
	struct clk *clk;
	unsigned long rate;
	int ret;

	/*
	 * A SoC may instantiate many of these blocks.  One free-running
	 * counter is all the kernel needs, so ignore the rest instead of
	 * failing their probe.
	 */
	if (cmsdk_apb_timer_registered)
		return 0;

	base = of_iomap(np, 0);
	if (!base) {
		pr_warn("%pOF: invalid base address\n", np);
		return -ENXIO;
	}

	clk = of_clk_get(np, 0);
	if (IS_ERR(clk)) {
		ret = PTR_ERR(clk);
		goto out_unmap;
	}

	ret = clk_prepare_enable(clk);
	if (ret)
		goto out_clk_put;

	rate = clk_get_rate(clk);
	if (!rate) {
		ret = -EINVAL;
		goto out_clk_disable;
	}

	/* Stop the counter, then make it free-running with interrupts masked. */
	writel_relaxed(0, base + CMSDK_APB_TIMER_CTRL);
	writel_relaxed(CMSDK_APB_TIMER_INTSTATUS_IRQ,
		       base + CMSDK_APB_TIMER_INTSTATUS);
	/* Writing RELOAD also loads VALUE. */
	writel_relaxed(U32_MAX, base + CMSDK_APB_TIMER_RELOAD);
	writel_relaxed(CMSDK_APB_TIMER_CTRL_EN, base + CMSDK_APB_TIMER_CTRL);

	ret = clocksource_mmio_init(base + CMSDK_APB_TIMER_VALUE,
				    "cmsdk-apb-timer", rate,
				    CMSDK_APB_TIMER_RATING, 32,
				    clocksource_mmio_readl_down);
	if (ret) {
		pr_err("%pOF: failed to init clocksource (%d)\n", np, ret);
		goto out_clk_disable;
	}

	cmsdk_apb_timer_registered = true;
	pr_info("%pOF: CMSDK APB timer registered as clocksource at %lu Hz\n",
		np, rate);

	return 0;

out_clk_disable:
	writel_relaxed(0, base + CMSDK_APB_TIMER_CTRL);
	clk_disable_unprepare(clk);
out_clk_put:
	clk_put(clk);
out_unmap:
	iounmap(base);
	pr_warn("%pOF: CMSDK APB timer registration failed (%d)\n", np, ret);

	return ret;
}

TIMER_OF_DECLARE(cmsdk_apb_timer, "arm,cmsdk-apb-timer",
		 cmsdk_apb_timer_of_register);
