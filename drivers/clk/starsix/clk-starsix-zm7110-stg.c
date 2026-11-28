// SPDX-License-Identifier: GPL-2.0
/*
 * Starsix ZM7110 System-Top-Group Clock Driver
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
#define ZM7110_STGCLK_OSC			(ZM7110_STGCLK_END + 0)
#define ZM7110_STGCLK_HIFI4_CORE		(ZM7110_STGCLK_END + 1)
#define ZM7110_STGCLK_STG_AXIAHB		(ZM7110_STGCLK_END + 2)
#define ZM7110_STGCLK_USB_125M			(ZM7110_STGCLK_END + 3)
#define ZM7110_STGCLK_CPU_BUS			(ZM7110_STGCLK_END + 4)
#define ZM7110_STGCLK_HIFI4_AXI			(ZM7110_STGCLK_END + 5)
#define ZM7110_STGCLK_NOCSTG_BUS		(ZM7110_STGCLK_END + 6)
#define ZM7110_STGCLK_APB_BUS			(ZM7110_STGCLK_END + 7)
#define ZM7110_STGCLK_EXT_END			(ZM7110_STGCLK_END + 8)

static const struct zm71x0_clk_data zm7110_stgclk_data[] = {
	/* hifi4 */
	ZM71X0_GATE(ZM7110_STGCLK_HIFI4_CLK_CORE, "hifi4_clk_core", 0,
		    ZM7110_STGCLK_HIFI4_CORE),
	/* usb */
	ZM71X0_GATE(ZM7110_STGCLK_USB0_APB, "usb0_apb", 0, ZM7110_STGCLK_APB_BUS),
	ZM71X0_GATE(ZM7110_STGCLK_USB0_UTMI_APB, "usb0_utmi_apb", 0, ZM7110_STGCLK_APB_BUS),
	ZM71X0_GATE(ZM7110_STGCLK_USB0_AXI, "usb0_axi", 0, ZM7110_STGCLK_STG_AXIAHB),
	ZM71X0_GDIV(ZM7110_STGCLK_USB0_LPM, "usb0_lpm", 0, 2, ZM7110_STGCLK_OSC),
	ZM71X0_GDIV(ZM7110_STGCLK_USB0_STB, "usb0_stb", 0, 4, ZM7110_STGCLK_OSC),
	ZM71X0_GATE(ZM7110_STGCLK_USB0_APP_125, "usb0_app_125", 0, ZM7110_STGCLK_USB_125M),
	ZM71X0__DIV(ZM7110_STGCLK_USB0_REFCLK, "usb0_refclk", 2, ZM7110_STGCLK_OSC),
	/* pci-e */
	ZM71X0_GATE(ZM7110_STGCLK_PCIE0_AXI_MST0, "pcie0_axi_mst0", 0,
		    ZM7110_STGCLK_STG_AXIAHB),
	ZM71X0_GATE(ZM7110_STGCLK_PCIE0_APB, "pcie0_apb", 0, ZM7110_STGCLK_APB_BUS),
	ZM71X0_GATE(ZM7110_STGCLK_PCIE0_TL, "pcie0_tl", 0, ZM7110_STGCLK_STG_AXIAHB),
	ZM71X0_GATE(ZM7110_STGCLK_PCIE1_AXI_MST0, "pcie1_axi_mst0", 0,
		    ZM7110_STGCLK_STG_AXIAHB),
	ZM71X0_GATE(ZM7110_STGCLK_PCIE1_APB, "pcie1_apb", 0, ZM7110_STGCLK_APB_BUS),
	ZM71X0_GATE(ZM7110_STGCLK_PCIE1_TL, "pcie1_tl", 0, ZM7110_STGCLK_STG_AXIAHB),
	ZM71X0_GATE(ZM7110_STGCLK_PCIE_SLV_MAIN, "pcie_slv_main", CLK_IS_CRITICAL,
		    ZM7110_STGCLK_STG_AXIAHB),
	/* security */
	ZM71X0_GATE(ZM7110_STGCLK_SEC_AHB, "sec_ahb", 0, ZM7110_STGCLK_STG_AXIAHB),
	ZM71X0_GATE(ZM7110_STGCLK_SEC_MISC_AHB, "sec_misc_ahb", 0, ZM7110_STGCLK_STG_AXIAHB),
	/* stg mtrx */
	ZM71X0_GATE(ZM7110_STGCLK_GRP0_MAIN, "mtrx_grp0_main", CLK_IS_CRITICAL,
		    ZM7110_STGCLK_CPU_BUS),
	ZM71X0_GATE(ZM7110_STGCLK_GRP0_BUS, "mtrx_grp0_bus", CLK_IS_CRITICAL,
		    ZM7110_STGCLK_NOCSTG_BUS),
	ZM71X0_GATE(ZM7110_STGCLK_GRP0_STG, "mtrx_grp0_stg", CLK_IS_CRITICAL,
		    ZM7110_STGCLK_STG_AXIAHB),
	ZM71X0_GATE(ZM7110_STGCLK_GRP1_MAIN, "mtrx_grp1_main", CLK_IS_CRITICAL,
		    ZM7110_STGCLK_CPU_BUS),
	ZM71X0_GATE(ZM7110_STGCLK_GRP1_BUS, "mtrx_grp1_bus", CLK_IS_CRITICAL,
		    ZM7110_STGCLK_NOCSTG_BUS),
	ZM71X0_GATE(ZM7110_STGCLK_GRP1_STG, "mtrx_grp1_stg", CLK_IS_CRITICAL,
		    ZM7110_STGCLK_STG_AXIAHB),
	ZM71X0_GATE(ZM7110_STGCLK_GRP1_HIFI, "mtrx_grp1_hifi", CLK_IS_CRITICAL,
		    ZM7110_STGCLK_HIFI4_AXI),
	/* e24_rvpi */
	ZM71X0_GDIV(ZM7110_STGCLK_E2_RTC, "e2_rtc", 0, 24, ZM7110_STGCLK_OSC),
	ZM71X0_GATE(ZM7110_STGCLK_E2_CORE, "e2_core", 0, ZM7110_STGCLK_STG_AXIAHB),
	ZM71X0_GATE(ZM7110_STGCLK_E2_DBG, "e2_dbg", 0, ZM7110_STGCLK_STG_AXIAHB),
	/* dw_sgdma1p */
	ZM71X0_GATE(ZM7110_STGCLK_DMA1P_AXI, "dma1p_axi", 0, ZM7110_STGCLK_STG_AXIAHB),
	ZM71X0_GATE(ZM7110_STGCLK_DMA1P_AHB, "dma1p_ahb", 0, ZM7110_STGCLK_STG_AXIAHB),
};

static int zm7110_stgcrg_probe(struct platform_device *pdev)
{
	struct zm71x0_clk_priv *priv;
	unsigned int idx;
	int ret;

	priv = devm_kzalloc(&pdev->dev, struct_size(priv, reg, ZM7110_STGCLK_END),
			    GFP_KERNEL);
	if (!priv)
		return -ENOMEM;

	spin_lock_init(&priv->rmw_lock);
	priv->num_reg = ZM7110_STGCLK_END;
	priv->dev = &pdev->dev;
	priv->base = devm_platform_ioremap_resource(pdev, 0);
	if (IS_ERR(priv->base))
		return PTR_ERR(priv->base);

	for (idx = 0; idx < ZM7110_STGCLK_END; idx++) {
		u32 max = zm7110_stgclk_data[idx].max;
		struct clk_parent_data parents[4] = {};
		struct clk_init_data init = {
			.name = zm7110_stgclk_data[idx].name,
			.ops = starsix_zm71x0_clk_ops(max),
			.parent_data = parents,
			.num_parents =
				((max & ZM71X0_CLK_MUX_MASK) >> ZM71X0_CLK_MUX_SHIFT) + 1,
			.flags = zm7110_stgclk_data[idx].flags,
		};
		struct zm71x0_clk *clk = &priv->reg[idx];
		const char *fw_name[ZM7110_STGCLK_EXT_END - ZM7110_STGCLK_END] = {
			"osc",
			"hifi4_core",
			"stg_axiahb",
			"usb_125m",
			"cpu_bus",
			"hifi4_axi",
			"nocstg_bus",
			"apb_bus"
		};
		unsigned int i;

		for (i = 0; i < init.num_parents; i++) {
			unsigned int pidx = zm7110_stgclk_data[idx].parents[i];

			if (pidx < ZM7110_STGCLK_END)
				parents[i].hw = &priv->reg[pidx].hw;
			else if (pidx < ZM7110_STGCLK_EXT_END)
				parents[i].fw_name = fw_name[pidx - ZM7110_STGCLK_END];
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

	return zm7110_reset_controller_register(priv, "rst-stg", 2);
}

static const struct of_device_id zm7110_stgcrg_match[] = {
	{ .compatible = "starsix,zm7110-stgcrg" },
	{ /* sentinel */ }
};
MODULE_DEVICE_TABLE(of, zm7110_stgcrg_match);

static struct platform_driver zm7110_stgcrg_driver = {
	.probe = zm7110_stgcrg_probe,
	.driver = {
		.name = "clk-starsix-zm7110-stg",
		.of_match_table = zm7110_stgcrg_match,
	},
};
module_platform_driver(zm7110_stgcrg_driver);

MODULE_AUTHOR("Xingyu Wu <xingyu.wu@starsixtech.com>");
MODULE_AUTHOR("Emil Renner Berthing <kernel@esmil.dk>");
MODULE_DESCRIPTION("Starsix ZM7110 System-Top-Group clock driver");
MODULE_LICENSE("GPL");
