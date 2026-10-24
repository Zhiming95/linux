// SPDX-License-Identifier: GPL-2.0
/*
 * Starsix ZM7110 Always-On Clock Driver
 *
 * Copyright (C) 2022 Emil Renner Berthing <kernel@esmil.dk>
 * Copyright (C) 2022 Starsix Technology Co., Ltd.
 */

#include <linux/clk-provider.h>
#include <linux/io.h>
#include <linux/platform_device.h>

#include <dt-bindings/clock/starsix,zm7110-crg.h>

#include "clk-starsix-zm7110.h"

/* external clocks */
#define ZM7110_AONCLK_OSC		(ZM7110_AONCLK_END + 0)
#define ZM7110_AONCLK_GMAC0_RMII_REFIN	(ZM7110_AONCLK_END + 1)
#define ZM7110_AONCLK_GMAC0_RGMII_RXIN	(ZM7110_AONCLK_END + 2)
#define ZM7110_AONCLK_STG_AXIAHB	(ZM7110_AONCLK_END + 3)
#define ZM7110_AONCLK_APB_BUS		(ZM7110_AONCLK_END + 4)
#define ZM7110_AONCLK_GMAC0_GTXCLK	(ZM7110_AONCLK_END + 5)
#define ZM7110_AONCLK_RTC_OSC		(ZM7110_AONCLK_END + 6)

static const struct zm71x0_clk_data zm7110_aonclk_data[] = {
	/* source */
	ZM71X0__DIV(ZM7110_AONCLK_OSC_DIV4, "osc_div4", 4, ZM7110_AONCLK_OSC),
	ZM71X0__MUX(ZM7110_AONCLK_APB_FUNC, "apb_func", 0, 2,
		    ZM7110_AONCLK_OSC_DIV4,
		    ZM7110_AONCLK_OSC),
	/* gmac0 */
	ZM71X0_GATE(ZM7110_AONCLK_GMAC0_AHB, "gmac0_ahb", 0, ZM7110_AONCLK_STG_AXIAHB),
	ZM71X0_GATE(ZM7110_AONCLK_GMAC0_AXI, "gmac0_axi", 0, ZM7110_AONCLK_STG_AXIAHB),
	ZM71X0__DIV(ZM7110_AONCLK_GMAC0_RMII_RTX, "gmac0_rmii_rtx", 30,
		    ZM7110_AONCLK_GMAC0_RMII_REFIN),
	ZM71X0_GMUX(ZM7110_AONCLK_GMAC0_TX, "gmac0_tx",
		    CLK_SET_RATE_PARENT | CLK_SET_RATE_NO_REPARENT, 2,
		    ZM7110_AONCLK_GMAC0_GTXCLK,
		    ZM7110_AONCLK_GMAC0_RMII_RTX),
	ZM71X0__INV(ZM7110_AONCLK_GMAC0_TX_INV, "gmac0_tx_inv", ZM7110_AONCLK_GMAC0_TX),
	ZM71X0__MUX(ZM7110_AONCLK_GMAC0_RX, "gmac0_rx", 0, 2,
		    ZM7110_AONCLK_GMAC0_RGMII_RXIN,
		    ZM7110_AONCLK_GMAC0_RMII_RTX),
	ZM71X0__INV(ZM7110_AONCLK_GMAC0_RX_INV, "gmac0_rx_inv", ZM7110_AONCLK_GMAC0_RX),
	/* otpc */
	ZM71X0_GATE(ZM7110_AONCLK_OTPC_APB, "otpc_apb", 0, ZM7110_AONCLK_APB_BUS),
	/* rtc */
	ZM71X0_GATE(ZM7110_AONCLK_RTC_APB, "rtc_apb", 0, ZM7110_AONCLK_APB_BUS),
	ZM71X0__DIV(ZM7110_AONCLK_RTC_INTERNAL, "rtc_internal", 1022, ZM7110_AONCLK_OSC),
	ZM71X0__MUX(ZM7110_AONCLK_RTC_32K, "rtc_32k", 0, 2,
		    ZM7110_AONCLK_RTC_OSC,
		    ZM7110_AONCLK_RTC_INTERNAL),
	ZM71X0_GATE(ZM7110_AONCLK_RTC_CAL, "rtc_cal", 0, ZM7110_AONCLK_OSC),
};

static int zm7110_aoncrg_probe(struct platform_device *pdev)
{
	struct zm71x0_clk_priv *priv;
	unsigned int idx;
	int ret;

	priv = devm_kzalloc(&pdev->dev,
			    struct_size(priv, reg, ZM7110_AONCLK_END),
			    GFP_KERNEL);
	if (!priv)
		return -ENOMEM;

	spin_lock_init(&priv->rmw_lock);
	priv->num_reg = ZM7110_AONCLK_END;
	priv->dev = &pdev->dev;
	priv->base = devm_platform_ioremap_resource(pdev, 0);
	if (IS_ERR(priv->base))
		return PTR_ERR(priv->base);

	for (idx = 0; idx < ZM7110_AONCLK_END; idx++) {
		u32 max = zm7110_aonclk_data[idx].max;
		struct clk_parent_data parents[4] = {};
		struct clk_init_data init = {
			.name = zm7110_aonclk_data[idx].name,
			.ops = starsix_zm71x0_clk_ops(max),
			.parent_data = parents,
			.num_parents =
				((max & ZM71X0_CLK_MUX_MASK) >> ZM71X0_CLK_MUX_SHIFT) + 1,
			.flags = zm7110_aonclk_data[idx].flags,
		};
		struct zm71x0_clk *clk = &priv->reg[idx];
		unsigned int i;

		for (i = 0; i < init.num_parents; i++) {
			unsigned int pidx = zm7110_aonclk_data[idx].parents[i];

			if (pidx < ZM7110_AONCLK_END)
				parents[i].hw = &priv->reg[pidx].hw;
			else if (pidx == ZM7110_AONCLK_OSC)
				parents[i].fw_name = "osc";
			else if (pidx == ZM7110_AONCLK_GMAC0_RMII_REFIN)
				parents[i].fw_name = "gmac0_rmii_refin";
			else if (pidx == ZM7110_AONCLK_GMAC0_RGMII_RXIN)
				parents[i].fw_name = "gmac0_rgmii_rxin";
			else if (pidx == ZM7110_AONCLK_STG_AXIAHB)
				parents[i].fw_name = "stg_axiahb";
			else if (pidx == ZM7110_AONCLK_APB_BUS)
				parents[i].fw_name = "apb_bus";
			else if (pidx == ZM7110_AONCLK_GMAC0_GTXCLK)
				parents[i].fw_name = "gmac0_gtxclk";
			else if (pidx == ZM7110_AONCLK_RTC_OSC)
				parents[i].fw_name = "rtc_osc";
		}

		clk->hw.init = &init;
		clk->idx = idx;
		clk->max_div = max & ZM71X0_CLK_DIV_MASK;

		ret = devm_clk_hw_register(&pdev->dev, &clk->hw);
		if (ret)
			return ret;
	}

	ret = devm_of_clk_add_hw_provider(&pdev->dev, zm71x0_clk_get, priv);
	if (ret)
		return ret;

	return zm7110_reset_controller_register(priv, "rst-aon", 1);
}

static const struct of_device_id zm7110_aoncrg_match[] = {
	{ .compatible = "starsix,zm7110-aoncrg" },
	{ /* sentinel */ }
};
MODULE_DEVICE_TABLE(of, zm7110_aoncrg_match);

static struct platform_driver zm7110_aoncrg_driver = {
	.probe = zm7110_aoncrg_probe,
	.driver = {
		.name = "clk-starsix-zm7110-aon",
		.of_match_table = zm7110_aoncrg_match,
	},
};
module_platform_driver(zm7110_aoncrg_driver);

MODULE_AUTHOR("Emil Renner Berthing");
MODULE_DESCRIPTION("Starsix ZM7110 always-on clock driver");
MODULE_LICENSE("GPL");
