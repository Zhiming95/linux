// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2021 Emil Renner Berthing <kernel@esmil.dk>
 * Copyright (C) 2021 Samin Guo <samin.guo@starsixtech.com>
 */

#include <linux/bits.h>
#include <linux/clk.h>
#include <linux/delay.h>
#include <linux/hwmon.h>
#include <linux/io.h>
#include <linux/iopoll.h>
#include <linux/module.h>
#include <linux/of.h>
#include <linux/platform_device.h>
#include <linux/reset.h>

/*
 * TempSensor reset. The RSTN can be de-asserted once the analog core has
 * powered up. Trst(min 100ns)
 * 0:reset  1:de-assert
 */
#define ZM7110_TEMP_RSTN	BIT(0)

/*
 * TempSensor analog core power down. The analog core will be powered up
 * Tpu(min 50us) after PD is de-asserted. RSTN should be held low until the
 * analog core is powered up.
 * 0:power up  1:power down
 */
#define ZM7110_TEMP_PD	BIT(1)

/*
 * TempSensor start conversion enable.
 * 0:disable  1:enable
 */
#define ZM7110_TEMP_RUN	BIT(2)

/*
 * TempSensor conversion value output.
 * Temp(C)=DOUT*Y/4094 - K
 */
#define ZM7110_TEMP_DOUT_POS	16
#define ZM7110_TEMP_DOUT_MSK	GENMASK(27, 16)

/* DOUT to Celcius conversion constants */
#define ZM7110_TEMP_Y1000	237500L
#define ZM7110_TEMP_Z	4094L
#define ZM7110_TEMP_K1000	81100L

struct zm7110_temp {
	void __iomem *regs;
	struct clk *clk_sense;
	struct clk *clk_bus;
	struct reset_control *rst_sense;
	struct reset_control *rst_bus;
	bool enabled;
};

static void zm7110_temp_power_up(struct zm7110_temp *zm7110_temp)
{
	/* make sure we're powered down first */
	writel(ZM7110_TEMP_PD, zm7110_temp->regs);
	udelay(1);

	writel(0, zm7110_temp->regs);
	/* wait t_pu(50us) + t_rst(100ns) */
	usleep_range(60, 200);

	/* de-assert reset */
	writel(ZM7110_TEMP_RSTN, zm7110_temp->regs);
	udelay(1); /* wait t_su(500ps) */
}

static void zm7110_temp_power_down(struct zm7110_temp *zm7110_temp)
{
	writel(ZM7110_TEMP_PD, zm7110_temp->regs);
}

static int zm7110_temp_run(struct zm7110_temp *zm7110_temp)
{
	u32 value;

	writel(ZM7110_TEMP_RSTN | ZM7110_TEMP_RUN, zm7110_temp->regs);

	/* DOUT is zero until the first continuous conversion completes. */
	return readl_poll_timeout(zm7110_temp->regs, value,
				  value & ZM7110_TEMP_DOUT_MSK, 100, 10000);
}

static void zm7110_temp_stop(struct zm7110_temp *zm7110_temp)
{
	writel(ZM7110_TEMP_RSTN, zm7110_temp->regs);
}

static int zm7110_temp_enable(struct zm7110_temp *zm7110_temp)
{
	int ret;

	if (zm7110_temp->enabled)
		return 0;

	ret = clk_prepare_enable(zm7110_temp->clk_bus);
	if (ret)
		return ret;
	ret = reset_control_deassert(zm7110_temp->rst_bus);
	if (ret)
		goto err_disable_bus;

	ret = clk_prepare_enable(zm7110_temp->clk_sense);
	if (ret)
		goto err_assert_bus;
	ret = reset_control_deassert(zm7110_temp->rst_sense);
	if (ret)
		goto err_disable_sense;

	zm7110_temp_power_up(zm7110_temp);
	ret = zm7110_temp_run(zm7110_temp);
	if (ret)
		goto err_power_down;
	zm7110_temp->enabled = true;
	return 0;

err_power_down:
	zm7110_temp_power_down(zm7110_temp);
	reset_control_assert(zm7110_temp->rst_sense);
err_disable_sense:
	clk_disable_unprepare(zm7110_temp->clk_sense);
err_assert_bus:
	reset_control_assert(zm7110_temp->rst_bus);
err_disable_bus:
	clk_disable_unprepare(zm7110_temp->clk_bus);
	return ret;
}

static int zm7110_temp_disable(struct zm7110_temp *zm7110_temp)
{
	if (!zm7110_temp->enabled)
		return 0;

	zm7110_temp_stop(zm7110_temp);
	zm7110_temp_power_down(zm7110_temp);
	reset_control_assert(zm7110_temp->rst_sense);
	clk_disable_unprepare(zm7110_temp->clk_sense);
	reset_control_assert(zm7110_temp->rst_bus);
	clk_disable_unprepare(zm7110_temp->clk_bus);
	zm7110_temp->enabled = false;
	return 0;
}

static void zm7110_temp_disable_action(void *data)
{
	zm7110_temp_disable(data);
}

static int zm7110_temp_convert(struct zm7110_temp *zm7110_temp, long *val)
{
	if (!zm7110_temp->enabled)
		return -ENODATA;

	/* calculate temperature in milli Celcius */
	*val = (long)((readl(zm7110_temp->regs) & ZM7110_TEMP_DOUT_MSK) >> ZM7110_TEMP_DOUT_POS)
		* ZM7110_TEMP_Y1000 / ZM7110_TEMP_Z - ZM7110_TEMP_K1000;

	return 0;
}

static umode_t zm7110_temp_is_visible(const void *data, enum hwmon_sensor_types type,
				  u32 attr, int channel)
{
	switch (type) {
	case hwmon_temp:
		switch (attr) {
		case hwmon_temp_enable:
			return 0644;
		case hwmon_temp_input:
			return 0444;
		default:
			return 0;
		}
	default:
		return 0;
	}
}

static int zm7110_temp_read(struct device *dev, enum hwmon_sensor_types type,
			u32 attr, int channel, long *val)
{
	struct zm7110_temp *zm7110_temp = dev_get_drvdata(dev);

	switch (type) {
	case hwmon_temp:
		switch (attr) {
		case hwmon_temp_enable:
			*val = zm7110_temp->enabled;
			return 0;
		case hwmon_temp_input:
			return zm7110_temp_convert(zm7110_temp, val);
		default:
			return -EINVAL;
		}
	default:
		return -EINVAL;
	}
}

static int zm7110_temp_write(struct device *dev, enum hwmon_sensor_types type,
			 u32 attr, int channel, long val)
{
	struct zm7110_temp *zm7110_temp = dev_get_drvdata(dev);

	switch (type) {
	case hwmon_temp:
		switch (attr) {
		case hwmon_temp_enable:
			if (val == 0)
				return zm7110_temp_disable(zm7110_temp);
			if (val == 1)
				return zm7110_temp_enable(zm7110_temp);
			return -EINVAL;
		default:
			return -EINVAL;
		}
	default:
		return -EINVAL;
	}
}

static const struct hwmon_channel_info *zm7110_temp_info[] = {
	HWMON_CHANNEL_INFO(chip, HWMON_C_REGISTER_TZ),
	HWMON_CHANNEL_INFO(temp, HWMON_T_ENABLE | HWMON_T_INPUT),
	NULL
};

static const struct hwmon_ops zm7110_temp_hwmon_ops = {
	.is_visible = zm7110_temp_is_visible,
	.read = zm7110_temp_read,
	.write = zm7110_temp_write,
};

static const struct hwmon_chip_info zm7110_temp_chip_info = {
	.ops = &zm7110_temp_hwmon_ops,
	.info = zm7110_temp_info,
};

static int zm7110_temp_probe(struct platform_device *pdev)
{
	struct device *dev = &pdev->dev;
	struct device *hwmon_dev;
	struct zm7110_temp *zm7110_temp;
	int ret;

	zm7110_temp = devm_kzalloc(dev, sizeof(*zm7110_temp), GFP_KERNEL);
	if (!zm7110_temp)
		return -ENOMEM;

	dev_set_drvdata(dev, zm7110_temp);

	zm7110_temp->regs = devm_platform_ioremap_resource(pdev, 0);
	if (IS_ERR(zm7110_temp->regs))
		return PTR_ERR(zm7110_temp->regs);

	zm7110_temp->clk_sense = devm_clk_get(dev, "sense");
	if (IS_ERR(zm7110_temp->clk_sense))
		return dev_err_probe(dev, PTR_ERR(zm7110_temp->clk_sense),
				     "error getting sense clock\n");

	zm7110_temp->clk_bus = devm_clk_get(dev, "bus");
	if (IS_ERR(zm7110_temp->clk_bus))
		return dev_err_probe(dev, PTR_ERR(zm7110_temp->clk_bus),
				     "error getting bus clock\n");

	zm7110_temp->rst_sense = devm_reset_control_get_exclusive(dev, "sense");
	if (IS_ERR(zm7110_temp->rst_sense))
		return dev_err_probe(dev, PTR_ERR(zm7110_temp->rst_sense),
				     "error getting sense reset\n");

	zm7110_temp->rst_bus = devm_reset_control_get_exclusive(dev, "bus");
	if (IS_ERR(zm7110_temp->rst_bus))
		return dev_err_probe(dev, PTR_ERR(zm7110_temp->rst_bus),
				     "error getting busreset\n");

	ret = reset_control_assert(zm7110_temp->rst_sense);
	if (ret)
		return dev_err_probe(dev, ret, "error asserting sense reset\n");

	ret = reset_control_assert(zm7110_temp->rst_bus);
	if (ret)
		return dev_err_probe(dev, ret, "error asserting bus reset\n");

	ret = devm_add_action(dev, zm7110_temp_disable_action, zm7110_temp);
	if (ret)
		return ret;

	ret = zm7110_temp_enable(zm7110_temp);
	if (ret)
		return dev_err_probe(dev, ret, "error enabling temperature sensor\n");

	hwmon_dev = devm_hwmon_device_register_with_info(dev, "zm7110_temp", zm7110_temp,
							 &zm7110_temp_chip_info, NULL);
	return PTR_ERR_OR_ZERO(hwmon_dev);
}

static const struct of_device_id zm7110_temp_of_match[] = {
	{ .compatible = "starsix,zm7100-temp" },
	{ .compatible = "starsix,zm7110-temp" },
	{ /* sentinel */ }
};
MODULE_DEVICE_TABLE(of, zm7110_temp_of_match);

static struct platform_driver zm7110_temp_driver = {
	.probe  = zm7110_temp_probe,
	.driver = {
		.name = "zm7110_temp",
		.of_match_table = zm7110_temp_of_match,
	},
};
module_platform_driver(zm7110_temp_driver);

MODULE_AUTHOR("Emil Renner Berthing");
MODULE_DESCRIPTION("Starsix ZM7110 temperature sensor driver");
MODULE_LICENSE("GPL");
