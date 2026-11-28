// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Reset driver for the Starsix ZM7110 SoC
 *
 * Copyright (C) 2022 STARSIX Technology Co., Ltd.
 */

#include <linux/auxiliary_bus.h>

#include <soc/starsix/reset-starsix-zm71x0.h>

#include "reset-starsix-zm71x0.h"

#include <dt-bindings/reset/starsix,zm7110-crg.h>

struct zm7110_reset_info {
	unsigned int nr_resets;
	unsigned int assert_offset;
	unsigned int status_offset;
};

static const struct zm7110_reset_info zm7110_sys_info = {
	.nr_resets = ZM7110_SYSRST_END,
	.assert_offset = 0x2F8,
	.status_offset = 0x308,
};

static const struct zm7110_reset_info zm7110_aon_info = {
	.nr_resets = ZM7110_AONRST_END,
	.assert_offset = 0x38,
	.status_offset = 0x3C,
};

static const struct zm7110_reset_info zm7110_stg_info = {
	.nr_resets = ZM7110_STGRST_END,
	.assert_offset = 0x74,
	.status_offset = 0x78,
};

static const struct zm7110_reset_info zm7110_isp_info = {
	.nr_resets = ZM7110_ISPRST_END,
	.assert_offset = 0x38,
	.status_offset = 0x3C,
};

static const struct zm7110_reset_info zm7110_vout_info = {
	.nr_resets = ZM7110_VOUTRST_END,
	.assert_offset = 0x48,
	.status_offset = 0x4C,
};

static int zm7110_reset_probe(struct auxiliary_device *adev,
			      const struct auxiliary_device_id *id)
{
	struct zm7110_reset_info *info = (struct zm7110_reset_info *)(id->driver_data);
	struct zm71x0_reset_adev *rdev = to_zm71x0_reset_adev(adev);
	void __iomem *base = rdev->base;

	if (!info || !base)
		return -ENODEV;

	return reset_starsix_zm71x0_register(&adev->dev, adev->dev.parent->of_node,
					      base + info->assert_offset,
					      base + info->status_offset,
					      NULL,
					      info->nr_resets,
					      NULL);
}

static const struct auxiliary_device_id zm7110_reset_ids[] = {
	{
		.name = "clk_starsix_zm7110_sys.rst-sys",
		.driver_data = (kernel_ulong_t)&zm7110_sys_info,
	},
	{
		.name = "clk_starsix_zm7110_sys.rst-aon",
		.driver_data = (kernel_ulong_t)&zm7110_aon_info,
	},
	{
		.name = "clk_starsix_zm7110_sys.rst-stg",
		.driver_data = (kernel_ulong_t)&zm7110_stg_info,
	},
	{
		.name = "clk_starsix_zm7110_sys.rst-isp",
		.driver_data = (kernel_ulong_t)&zm7110_isp_info,
	},
	{
		.name = "clk_starsix_zm7110_sys.rst-vo",
		.driver_data = (kernel_ulong_t)&zm7110_vout_info,
	},
	{ /* sentinel */ }
};
MODULE_DEVICE_TABLE(auxiliary, zm7110_reset_ids);

static struct auxiliary_driver zm7110_reset_driver = {
	.probe		= zm7110_reset_probe,
	.id_table	= zm7110_reset_ids,
};
module_auxiliary_driver(zm7110_reset_driver);

MODULE_AUTHOR("Hal Feng <hal.feng@starsixtech.com>");
MODULE_DESCRIPTION("Starsix ZM7110 reset driver");
MODULE_LICENSE("GPL");
