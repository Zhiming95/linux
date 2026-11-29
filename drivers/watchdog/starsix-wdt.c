// SPDX-License-Identifier: GPL-2.0
/*
 * Starsix Watchdog driver
 *
 * Copyright (C) 2022 Starsix Technology Co., Ltd.
 */

#include <linux/clk.h>
#include <linux/iopoll.h>
#include <linux/limits.h>
#include <linux/math.h>
#include <linux/math64.h>
#include <linux/module.h>
#include <linux/of.h>
#include <linux/platform_device.h>
#include <linux/pm_runtime.h>
#include <linux/reset.h>
#include <linux/watchdog.h>

/* ZM7100 Watchdog register define */
#define STARSIX_WDT_ZM7100_INTSTAUS	0x000
#define STARSIX_WDT_ZM7100_CONTROL	0x104
#define STARSIX_WDT_ZM7100_LOAD	0x108
#define STARSIX_WDT_ZM7100_EN		0x110
#define STARSIX_WDT_ZM7100_RELOAD	0x114	/* Write 0 or 1 to reload preset value */
#define STARSIX_WDT_ZM7100_VALUE	0x118
#define STARSIX_WDT_ZM7100_INTCLR	0x120	/*
						 * [0]: Write 1 to clear interrupt
						 * [1]: 1 mean clearing and 0 mean complete
						 * [31:2]: reserved.
						 */
#define STARSIX_WDT_ZM7100_LOCK	0x13c	/* write 0x378f0765 to unlock */

/* ZM7110 Watchdog register define */
#define STARSIX_WDT_ZM7110_LOAD	0x000
#define STARSIX_WDT_ZM7110_VALUE	0x004
#define STARSIX_WDT_ZM7110_CONTROL	0x008	/*
						 * [0]: reset enable;
						 * [1]: interrupt enable && watchdog enable
						 * [31:2]: reserved.
						 */
#define STARSIX_WDT_ZM7110_INTCLR	0x00c	/* clear intterupt and reload the counter */
#define STARSIX_WDT_ZM7110_IMS		0x014
#define STARSIX_WDT_ZM7110_LOCK	0xc00	/* write 0x1ACCE551 to unlock */

/* WDOGCONTROL */
#define STARSIX_WDT_ENABLE			0x1
#define STARSIX_WDT_EN_SHIFT			0
#define STARSIX_WDT_RESET_EN			0x1
#define STARSIX_WDT_ZM7100_RST_EN_SHIFT	0
#define STARSIX_WDT_ZM7110_RST_EN_SHIFT	1

/* WDOGLOCK */
#define STARSIX_WDT_ZM7100_UNLOCK_KEY		0x378f0765
#define STARSIX_WDT_ZM7110_UNLOCK_KEY		0x1acce551

/* WDOGINTCLR */
#define STARSIX_WDT_INTCLR			0x1
#define STARSIX_WDT_ZM7100_INTCLR_AVA_SHIFT	1	/* Watchdog can clear interrupt when 0 */

#define STARSIX_WDT_MAXCNT			0xffffffff
#define STARSIX_WDT_DEFAULT_TIME		(15)
#define STARSIX_WDT_DELAY_US			0
#define STARSIX_WDT_TIMEOUT_US			10000

/* module parameter */
#define STARSIX_WDT_EARLY_ENA			0

static bool nowayout = WATCHDOG_NOWAYOUT;
static int heartbeat;
static bool early_enable = STARSIX_WDT_EARLY_ENA;

module_param(heartbeat, int, 0);
module_param(early_enable, bool, 0);
module_param(nowayout, bool, 0);

MODULE_PARM_DESC(heartbeat, "Watchdog heartbeat in seconds. (default="
		 __MODULE_STRING(STARSIX_WDT_DEFAULT_TIME) ")");
MODULE_PARM_DESC(early_enable,
		 "Watchdog is started at boot time if set to 1, default="
		 __MODULE_STRING(STARSIX_WDT_EARLY_ENA));
MODULE_PARM_DESC(nowayout, "Watchdog cannot be stopped once started (default="
		 __MODULE_STRING(WATCHDOG_NOWAYOUT) ")");

struct starsix_wdt_variant {
	unsigned int control;		/* Watchdog Control Register for reset enable */
	unsigned int load;		/* Watchdog Load register */
	unsigned int reload;		/* Watchdog Reload Control register */
	unsigned int enable;		/* Watchdog Enable Register */
	unsigned int value;		/* Watchdog Counter Value Register */
	unsigned int int_clr;		/* Watchdog Interrupt Clear Register */
	unsigned int unlock;		/* Watchdog Lock Register */
	unsigned int int_status;	/* Watchdog Interrupt Status Register */

	u32 unlock_key;
	char enrst_shift;
	char en_shift;
	bool intclr_check;		/*  whether need to check it before clearing interrupt */
	char intclr_ava_shift;
	bool double_timeout;		/* The watchdog need twice timeout to reboot */
};

struct starsix_wdt {
	struct watchdog_device wdd;
	spinlock_t lock;		/* spinlock for register handling */
	void __iomem *base;
	struct clk *core_clk;
	struct clk *apb_clk;
	const struct starsix_wdt_variant *variant;
	unsigned long freq;
	u32 count;			/* count of timeout */
	u32 reload;			/* restore the count */
	bool pm_owned;			/* driver holds runtime-PM usage from start */
};

/* Register layout and configuration for the ZM7100 */
static const struct starsix_wdt_variant starsix_wdt_zm7100_variant = {
	.control = STARSIX_WDT_ZM7100_CONTROL,
	.load = STARSIX_WDT_ZM7100_LOAD,
	.reload = STARSIX_WDT_ZM7100_RELOAD,
	.enable = STARSIX_WDT_ZM7100_EN,
	.value = STARSIX_WDT_ZM7100_VALUE,
	.int_clr = STARSIX_WDT_ZM7100_INTCLR,
	.unlock = STARSIX_WDT_ZM7100_LOCK,
	.unlock_key = STARSIX_WDT_ZM7100_UNLOCK_KEY,
	.int_status = STARSIX_WDT_ZM7100_INTSTAUS,
	.enrst_shift = STARSIX_WDT_ZM7100_RST_EN_SHIFT,
	.en_shift = STARSIX_WDT_EN_SHIFT,
	.intclr_check = true,
	.intclr_ava_shift = STARSIX_WDT_ZM7100_INTCLR_AVA_SHIFT,
	.double_timeout = false,
};

/* Register layout and configuration for the ZM7110 */
static const struct starsix_wdt_variant starsix_wdt_zm7110_variant = {
	.control = STARSIX_WDT_ZM7110_CONTROL,
	.load = STARSIX_WDT_ZM7110_LOAD,
	.enable = STARSIX_WDT_ZM7110_CONTROL,
	.value = STARSIX_WDT_ZM7110_VALUE,
	.int_clr = STARSIX_WDT_ZM7110_INTCLR,
	.unlock = STARSIX_WDT_ZM7110_LOCK,
	.unlock_key = STARSIX_WDT_ZM7110_UNLOCK_KEY,
	.int_status = STARSIX_WDT_ZM7110_IMS,
	.enrst_shift = STARSIX_WDT_ZM7110_RST_EN_SHIFT,
	.en_shift = STARSIX_WDT_EN_SHIFT,
	.intclr_check = false,
	.double_timeout = true,
};

static int starsix_wdt_enable_clock(struct starsix_wdt *wdt)
{
	int ret;

	ret = clk_prepare_enable(wdt->apb_clk);
	if (ret)
		return dev_err_probe(wdt->wdd.parent, ret, "failed to enable apb clock\n");

	ret = clk_prepare_enable(wdt->core_clk);
	if (ret) {
		clk_disable_unprepare(wdt->apb_clk);
		return dev_err_probe(wdt->wdd.parent, ret, "failed to enable core clock\n");
	}

	return 0;
}

static void starsix_wdt_disable_clock(struct starsix_wdt *wdt)
{
	clk_disable_unprepare(wdt->core_clk);
	clk_disable_unprepare(wdt->apb_clk);
}

static inline int starsix_wdt_get_clock(struct starsix_wdt *wdt)
{
	struct device *dev = wdt->wdd.parent;

	wdt->apb_clk = devm_clk_get(dev, "apb");
	if (IS_ERR(wdt->apb_clk))
		return dev_err_probe(dev, PTR_ERR(wdt->apb_clk), "failed to get apb clock\n");

	wdt->core_clk = devm_clk_get(dev, "core");
	if (IS_ERR(wdt->core_clk))
		return dev_err_probe(dev, PTR_ERR(wdt->core_clk), "failed to get core clock\n");

	return 0;
}

static inline int starsix_wdt_reset_init(struct device *dev)
{
	struct reset_control *rsts;
	int ret;

	rsts = devm_reset_control_array_get_exclusive(dev);
	if (IS_ERR(rsts))
		return dev_err_probe(dev, PTR_ERR(rsts), "failed to get resets\n");

	ret = reset_control_deassert(rsts);
	if (ret)
		return dev_err_probe(dev, ret, "failed to deassert resets\n");

	return 0;
}

static unsigned int starsix_wdt_ticks_to_sec(struct starsix_wdt *wdt, u64 ticks)
{
	if (!wdt->freq)
		return 0;
	return DIV_ROUND_CLOSEST_ULL(ticks, wdt->freq);
}

/* Write unlock-key to unlock. Write other value to lock. */
static void starsix_wdt_unlock(struct starsix_wdt *wdt)
	__acquires(&wdt->lock)
{
	spin_lock(&wdt->lock);
	writel(wdt->variant->unlock_key, wdt->base + wdt->variant->unlock);
}

static void starsix_wdt_lock(struct starsix_wdt *wdt)
	__releases(&wdt->lock)
{
	writel(~wdt->variant->unlock_key, wdt->base + wdt->variant->unlock);
	spin_unlock(&wdt->lock);
}

/* enable watchdog interrupt to reset/reboot */
static void starsix_wdt_enable_reset(struct starsix_wdt *wdt)
{
	u32 val;

	val = readl(wdt->base + wdt->variant->control);
	val |= STARSIX_WDT_RESET_EN << wdt->variant->enrst_shift;
	writel(val, wdt->base + wdt->variant->control);
}

/* interrupt status whether has been raised from the counter */
static bool starsix_wdt_raise_irq_status(struct starsix_wdt *wdt)
{
	return !!readl(wdt->base + wdt->variant->int_status);
}

/* waiting interrupt can be free to clear */
static int starsix_wdt_wait_int_free(struct starsix_wdt *wdt)
{
	u32 value;

	return readl_poll_timeout_atomic(wdt->base + wdt->variant->int_clr, value,
					 !(value & BIT(wdt->variant->intclr_ava_shift)),
					 STARSIX_WDT_DELAY_US, STARSIX_WDT_TIMEOUT_US);
}

/* clear interrupt signal before initialization or reload */
static int starsix_wdt_int_clr(struct starsix_wdt *wdt)
{
	int ret;

	if (wdt->variant->intclr_check) {
		ret = starsix_wdt_wait_int_free(wdt);
		if (ret)
			return dev_err_probe(wdt->wdd.parent, ret,
					     "watchdog is not ready to clear interrupt.\n");
	}
	writel(STARSIX_WDT_INTCLR, wdt->base + wdt->variant->int_clr);

	return 0;
}

static inline void starsix_wdt_set_count(struct starsix_wdt *wdt, u32 val)
{
	writel(val, wdt->base + wdt->variant->load);
}

static inline u32 starsix_wdt_get_count(struct starsix_wdt *wdt)
{
	return readl(wdt->base + wdt->variant->value);
}

/* enable watchdog */
static inline void starsix_wdt_enable(struct starsix_wdt *wdt)
{
	u32 val;

	val = readl(wdt->base + wdt->variant->enable);
	val |= STARSIX_WDT_ENABLE << wdt->variant->en_shift;
	writel(val, wdt->base + wdt->variant->enable);
}

/* disable watchdog */
static inline void starsix_wdt_disable(struct starsix_wdt *wdt)
{
	u32 val;

	val = readl(wdt->base + wdt->variant->enable);
	val &= ~(STARSIX_WDT_ENABLE << wdt->variant->en_shift);
	writel(val, wdt->base + wdt->variant->enable);
}

static inline void starsix_wdt_set_reload_count(struct starsix_wdt *wdt, u32 count)
{
	starsix_wdt_set_count(wdt, count);

	/* 7100 need set any value to reload register and could reload value to counter */
	if (wdt->variant->reload)
		writel(0x1, wdt->base + wdt->variant->reload);
}

static unsigned int starsix_wdt_max_timeout(struct starsix_wdt *wdt)
{
	u64 total_ticks;

	if (!wdt->freq)
		return 0;

	/*
	 * double_timeout: hardware counter reloads once more after the first
	 * expiry, so wall-clock capacity is 2*MAXCNT ticks at core rate.
	 * Use integer floor on actual freq (safe for odd rates).
	 */
	if (wdt->variant->double_timeout)
		total_ticks = 2ULL * STARSIX_WDT_MAXCNT;
	else
		total_ticks = STARSIX_WDT_MAXCNT;

	total_ticks = div_u64(total_ticks, wdt->freq);
	if (!total_ticks)
		return 0;
	if (total_ticks > UINT_MAX)
		return UINT_MAX;
	return (unsigned int)total_ticks;
}

static unsigned int starsix_wdt_get_timeleft(struct watchdog_device *wdd)
{
	struct starsix_wdt *wdt = watchdog_get_drvdata(wdd);
	u64 ticks;

	/*
	 * Inactive path may run with runtime-PM suspended (clocks gated).
	 * Do not touch MMIO without the owned start reference.
	 */
	if (!wdt->pm_owned || !wdt->freq)
		return 0;

	/*
	 * double_timeout: until first IRQ the remaining wall-clock is
	 * current count plus programmed half-count (u64; can exceed U32_MAX).
	 */
	ticks = starsix_wdt_get_count(wdt);
	if (wdt->variant->double_timeout && !starsix_wdt_raise_irq_status(wdt))
		ticks += wdt->count;

	return starsix_wdt_ticks_to_sec(wdt, ticks);
}

static int starsix_wdt_keepalive(struct watchdog_device *wdd)
{
	struct starsix_wdt *wdt = watchdog_get_drvdata(wdd);
	int ret;

	if (!wdt->pm_owned)
		return -EINVAL;

	starsix_wdt_unlock(wdt);
	ret = starsix_wdt_int_clr(wdt);
	if (ret)
		goto exit;

	starsix_wdt_set_reload_count(wdt, wdt->count);

exit:
	/* exit with releasing spinlock and locking registers */
	starsix_wdt_lock(wdt);
	return ret;
}

static int starsix_wdt_start(struct starsix_wdt *wdt)
{
	int ret;

	starsix_wdt_unlock(wdt);
	/* disable watchdog, to be safe */
	starsix_wdt_disable(wdt);

	starsix_wdt_enable_reset(wdt);
	ret = starsix_wdt_int_clr(wdt);
	if (ret)
		goto exit;

	starsix_wdt_set_count(wdt, wdt->count);
	starsix_wdt_enable(wdt);

exit:
	starsix_wdt_lock(wdt);
	return ret;
}

static void starsix_wdt_stop(struct starsix_wdt *wdt)
{
	starsix_wdt_unlock(wdt);
	starsix_wdt_disable(wdt);
	starsix_wdt_lock(wdt);
}

static int starsix_wdt_pm_start(struct watchdog_device *wdd)
{
	struct starsix_wdt *wdt = watchdog_get_drvdata(wdd);
	int ret;

	/* already own the usage ref from a prior start */
	if (wdt->pm_owned)
		return starsix_wdt_start(wdt);

	/* resume_and_get does not leave a usage ref on failure */
	ret = pm_runtime_resume_and_get(wdd->parent);
	if (ret)
		return ret;

	ret = starsix_wdt_start(wdt);
	if (ret) {
		pm_runtime_put(wdd->parent);
		return ret;
	}

	wdt->pm_owned = true;
	return 0;
}

static int starsix_wdt_pm_stop(struct watchdog_device *wdd)
{
	struct starsix_wdt *wdt = watchdog_get_drvdata(wdd);

	/* idempotent: second core path must not write gated MMIO or put again */
	if (!wdt->pm_owned)
		return 0;

	starsix_wdt_stop(wdt);
	if (pm_runtime_enabled(wdd->parent)) {
		/* put_sync residual usage >0 is success */
		pm_runtime_put_sync(wdd->parent);
	}
	wdt->pm_owned = false;
	return 0;
}

static int starsix_wdt_set_timeout(struct watchdog_device *wdd,
				    unsigned int timeout)
{
	struct starsix_wdt *wdt = watchdog_get_drvdata(wdd);
	u64 count;

	if (!wdt->freq || !wdt->wdd.max_timeout)
		return -EINVAL;
	if (timeout < wdd->min_timeout || timeout > wdd->max_timeout)
		return -EINVAL;

	count = (u64)timeout * wdt->freq;

	/* some watchdogs take two timeouts to reset */
	if (wdt->variant->double_timeout)
		count = DIV_ROUND_UP(count, 2);

	if (count > STARSIX_WDT_MAXCNT)
		return -EINVAL;

	/*
	 * Program hardware only while this driver holds the start reference.
	 * Stopped/runtime-suspended path just caches software state; start
	 * always programs wdt->count on the next WDIOC_SETOPEN/keepalive.
	 */
	wdt->count = (u32)count;
	wdd->timeout = timeout;

	if (!wdt->pm_owned)
		return 0;

	starsix_wdt_unlock(wdt);
	starsix_wdt_disable(wdt);
	starsix_wdt_set_reload_count(wdt, wdt->count);
	starsix_wdt_enable(wdt);
	starsix_wdt_lock(wdt);

	return 0;
}

#define STARSIX_WDT_OPTIONS (WDIOF_SETTIMEOUT | WDIOF_KEEPALIVEPING | WDIOF_MAGICCLOSE)

static const struct watchdog_info starsix_wdt_info = {
	.options = STARSIX_WDT_OPTIONS,
	.identity = "Starsix Watchdog",
};

static const struct watchdog_ops starsix_wdt_ops = {
	.owner = THIS_MODULE,
	.start = starsix_wdt_pm_start,
	.stop = starsix_wdt_pm_stop,
	.ping = starsix_wdt_keepalive,
	.set_timeout = starsix_wdt_set_timeout,
	.get_timeleft = starsix_wdt_get_timeleft,
};

static int starsix_wdt_probe(struct platform_device *pdev)
{
	struct starsix_wdt *wdt;
	bool probe_get = true;
	int ret;

	wdt = devm_kzalloc(&pdev->dev, sizeof(*wdt), GFP_KERNEL);
	if (!wdt)
		return -ENOMEM;

	wdt->base = devm_platform_ioremap_resource(pdev, 0);
	if (IS_ERR(wdt->base))
		return dev_err_probe(&pdev->dev, PTR_ERR(wdt->base), "error mapping registers\n");

	wdt->wdd.parent = &pdev->dev;
	ret = starsix_wdt_get_clock(wdt);
	if (ret)
		return ret;

	platform_set_drvdata(pdev, wdt);
	pm_runtime_enable(&pdev->dev);
	if (pm_runtime_enabled(&pdev->dev)) {
		ret = pm_runtime_resume_and_get(&pdev->dev);
		if (ret < 0) {
			pm_runtime_disable(&pdev->dev);
			return ret;
		}
	} else {
		/* runtime PM is disabled but clocks need to be enabled */
		ret = starsix_wdt_enable_clock(wdt);
		if (ret) {
			pm_runtime_disable(&pdev->dev);
			return ret;
		}
	}

	ret = starsix_wdt_reset_init(&pdev->dev);
	if (ret)
		goto err_exit;

	watchdog_set_drvdata(&wdt->wdd, wdt);
	wdt->wdd.info = &starsix_wdt_info;
	wdt->wdd.ops = &starsix_wdt_ops;
	wdt->variant = of_device_get_match_data(&pdev->dev);
	spin_lock_init(&wdt->lock);

	wdt->freq = clk_get_rate(wdt->core_clk);
	if (!wdt->freq) {
		dev_err(&pdev->dev, "get clock rate failed.\n");
		ret = -EINVAL;
		goto err_exit;
	}

	wdt->wdd.min_timeout = 1;
	wdt->wdd.max_timeout = starsix_wdt_max_timeout(wdt);
	if (!wdt->wdd.max_timeout) {
		dev_err(&pdev->dev, "invalid max timeout for core rate %lu\n",
			wdt->freq);
		ret = -EINVAL;
		goto err_exit;
	}
	wdt->wdd.timeout = STARSIX_WDT_DEFAULT_TIME;
	ret = watchdog_init_timeout(&wdt->wdd, heartbeat, &pdev->dev);
	if (ret)
		goto err_exit;
	ret = starsix_wdt_set_timeout(&wdt->wdd, wdt->wdd.timeout);
	if (ret)
		goto err_exit;

	watchdog_set_nowayout(&wdt->wdd, nowayout);
	watchdog_stop_on_reboot(&wdt->wdd);
	watchdog_stop_on_unregister(&wdt->wdd);

	if (early_enable) {
		ret = starsix_wdt_start(wdt);
		if (ret)
			goto err_exit;
		set_bit(WDOG_HW_RUNNING, &wdt->wdd.status);
		/* probe still holds resume_and_get; mark ownership */
		wdt->pm_owned = true;
	} else {
		starsix_wdt_stop(wdt);
	}

	ret = watchdog_register_device(&wdt->wdd);
	if (ret) {
		/*
		 * Failed register after early start: stop hardware while the
		 * probe runtime-PM reference is still valid. Do not pm_put
		 * here — err_exit releases that reference exactly once.
		 */
		if (wdt->pm_owned) {
			starsix_wdt_stop(wdt);
			wdt->pm_owned = false;
		}
		goto err_exit;
	}

	if (!early_enable) {
		if (pm_runtime_enabled(&pdev->dev)) {
			/* positive residual usage from put is success, not error */
			pm_runtime_put_sync(&pdev->dev);
			probe_get = false;
		}
	}

	return 0;

err_exit:
	if (!probe_get)
		goto disable_pm;
	if (pm_runtime_enabled(&pdev->dev)) {
		/* balance resume_and_get from probe; put may return >0 */
		pm_runtime_put_sync(&pdev->dev);
	} else {
		/* no runtime PM: clocks were enabled manually above */
		starsix_wdt_disable_clock(wdt);
	}
disable_pm:
	pm_runtime_disable(&pdev->dev);

	return ret;
}

static void starsix_wdt_remove(struct platform_device *pdev)
{
	struct starsix_wdt *wdt = platform_get_drvdata(pdev);

	/*
	 * unregister may call ops->stop/put when STOP_ON_UNREGISTER is set.
	 * After that pm_owned is false and clocks may be gated — do not
	 * write MMIO again.
	 */
	watchdog_unregister_device(&wdt->wdd);

	if (wdt->pm_owned)
		starsix_wdt_pm_stop(&wdt->wdd);

	if (pm_runtime_enabled(&pdev->dev))
		pm_runtime_disable(&pdev->dev);
	else
		/* disable clock without PM */
		starsix_wdt_disable_clock(wdt);
}

static void starsix_wdt_shutdown(struct platform_device *pdev)
{
	struct starsix_wdt *wdt = platform_get_drvdata(pdev);

	/*
	 * watchdog_reboot_notifier may already have called ops->stop and
	 * released the usage ref, but it does not clear WDOG_HW_RUNNING.
	 * Only stop/put when this driver still owns the start reference.
	 */
	if (wdt->pm_owned) {
		starsix_wdt_pm_stop(&wdt->wdd);
		clear_bit(WDOG_HW_RUNNING, &wdt->wdd.status);
	}
}

static int starsix_wdt_suspend(struct device *dev)
{
	struct starsix_wdt *wdt = dev_get_drvdata(dev);

	/* Save watchdog state, and turn it off. */
	wdt->reload = starsix_wdt_get_count(wdt);

	/* Note that WTCNT doesn't need to be saved. */
	starsix_wdt_stop(wdt);

	return pm_runtime_force_suspend(dev);
}

static int starsix_wdt_resume(struct device *dev)
{
	struct starsix_wdt *wdt = dev_get_drvdata(dev);
	int ret;

	ret = pm_runtime_force_resume(dev);
	if (ret)
		return ret;

	starsix_wdt_unlock(wdt);
	/* Restore watchdog state. */
	starsix_wdt_set_reload_count(wdt, wdt->reload);
	starsix_wdt_lock(wdt);

	if (watchdog_active(&wdt->wdd))
		return starsix_wdt_start(wdt);

	return 0;
}

static int starsix_wdt_runtime_suspend(struct device *dev)
{
	struct starsix_wdt *wdt = dev_get_drvdata(dev);

	starsix_wdt_disable_clock(wdt);

	return 0;
}

static int starsix_wdt_runtime_resume(struct device *dev)
{
	struct starsix_wdt *wdt = dev_get_drvdata(dev);

	return starsix_wdt_enable_clock(wdt);
}

static const struct dev_pm_ops starsix_wdt_pm_ops = {
	RUNTIME_PM_OPS(starsix_wdt_runtime_suspend, starsix_wdt_runtime_resume, NULL)
	SYSTEM_SLEEP_PM_OPS(starsix_wdt_suspend, starsix_wdt_resume)
};

static const struct of_device_id starsix_wdt_match[] = {
	{ .compatible = "starsix,zm7100-wdt", .data = &starsix_wdt_zm7100_variant },
	{ .compatible = "starsix,zm7110-wdt", .data = &starsix_wdt_zm7110_variant },
	{ /* sentinel */ }
};
MODULE_DEVICE_TABLE(of, starsix_wdt_match);

static struct platform_driver starsix_wdt_driver = {
	.probe = starsix_wdt_probe,
	.remove = starsix_wdt_remove,
	.shutdown = starsix_wdt_shutdown,
	.driver = {
		.name = "starsix-wdt",
		.pm = pm_ptr(&starsix_wdt_pm_ops),
		.of_match_table = starsix_wdt_match,
	},
};
module_platform_driver(starsix_wdt_driver);

MODULE_AUTHOR("Xingyu Wu <xingyu.wu@starsixtech.com>");
MODULE_AUTHOR("Samin Guo <samin.guo@starsixtech.com>");
MODULE_DESCRIPTION("Starsix Watchdog Device Driver");
MODULE_LICENSE("GPL");
