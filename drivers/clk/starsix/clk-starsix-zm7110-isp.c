// SPDX-License-Identifier: GPL-2.0
/*
 * Starsix ZM7110 Image-Signal-Process Clock Driver
 *
 * Copyright (C) 2022-2023 Starsix Technology Co., Ltd.
 */

#include <linux/clk.h>
#include <linux/clk-provider.h>
#include <linux/io.h>
#include <linux/platform_device.h>
#include <linux/pm_runtime.h>
#include <linux/reset.h>

#include <dt-bindings/clock/starsix,zm7110-crg.h>

#include "clk-starsix-zm7110.h"

/* external clocks */
#define ZM7110_ISPCLK_ISP_TOP_CORE		(ZM7110_ISPCLK_END + 0)
#define ZM7110_ISPCLK_ISP_TOP_AXI		(ZM7110_ISPCLK_END + 1)
#define ZM7110_ISPCLK_NOC_BUS_ISP_AXI		(ZM7110_ISPCLK_END + 2)
#define ZM7110_ISPCLK_DVP_CLK			(ZM7110_ISPCLK_END + 3)
#define ZM7110_ISPCLK_EXT_END			(ZM7110_ISPCLK_END + 4)

static struct clk_bulk_data zm7110_isp_top_clks[] = {
	{ .id = "isp_top_core" },
	{ .id = "isp_top_axi" }
};

static const struct zm71x0_clk_data zm7110_ispclk_data[] = {
	/* syscon */
	ZM71X0__DIV(ZM7110_ISPCLK_DOM4_APB_FUNC, "dom4_apb_func", 15,
		    ZM7110_ISPCLK_ISP_TOP_AXI),
	ZM71X0__DIV(ZM7110_ISPCLK_MIPI_RX0_PXL, "mipi_rx0_pxl", 8,
		    ZM7110_ISPCLK_ISP_TOP_CORE),
	ZM71X0__INV(ZM7110_ISPCLK_DVP_INV, "dvp_inv", ZM7110_ISPCLK_DVP_CLK),
	/* vin */
	ZM71X0__DIV(ZM7110_ISPCLK_M31DPHY_CFG_IN, "m31dphy_cfg_in", 16,
		    ZM7110_ISPCLK_ISP_TOP_CORE),
	ZM71X0__DIV(ZM7110_ISPCLK_M31DPHY_REF_IN, "m31dphy_ref_in", 16,
		    ZM7110_ISPCLK_ISP_TOP_CORE),
	ZM71X0__DIV(ZM7110_ISPCLK_M31DPHY_TX_ESC_LAN0, "m31dphy_tx_esc_lan0", 60,
		    ZM7110_ISPCLK_ISP_TOP_CORE),
	ZM71X0_GATE(ZM7110_ISPCLK_VIN_APB, "vin_apb", 0,
		    ZM7110_ISPCLK_DOM4_APB_FUNC),
	ZM71X0__DIV(ZM7110_ISPCLK_VIN_SYS, "vin_sys", 8, ZM7110_ISPCLK_ISP_TOP_CORE),
	ZM71X0_GATE(ZM7110_ISPCLK_VIN_PIXEL_IF0, "vin_pixel_if0", 0,
		    ZM7110_ISPCLK_MIPI_RX0_PXL),
	ZM71X0_GATE(ZM7110_ISPCLK_VIN_PIXEL_IF1, "vin_pixel_if1", 0,
		    ZM7110_ISPCLK_MIPI_RX0_PXL),
	ZM71X0_GATE(ZM7110_ISPCLK_VIN_PIXEL_IF2, "vin_pixel_if2", 0,
		    ZM7110_ISPCLK_MIPI_RX0_PXL),
	ZM71X0_GATE(ZM7110_ISPCLK_VIN_PIXEL_IF3, "vin_pixel_if3", 0,
		    ZM7110_ISPCLK_MIPI_RX0_PXL),
	ZM71X0__MUX(ZM7110_ISPCLK_VIN_P_AXI_WR, "vin_p_axi_wr", 0, 2,
		    ZM7110_ISPCLK_MIPI_RX0_PXL,
		    ZM7110_ISPCLK_DVP_INV),
	/* ispv2_top_wrapper */
	ZM71X0_GMUX(ZM7110_ISPCLK_ISPV2_TOP_WRAPPER_C, "ispv2_top_wrapper_c", 0, 2,
		    ZM7110_ISPCLK_MIPI_RX0_PXL,
		    ZM7110_ISPCLK_DVP_INV),
};

static inline int zm7110_isp_top_rst_init(struct zm71x0_clk_priv *priv)
{
	struct reset_control *top_rsts;

	/* The resets should be shared and other ISP modules will use its. */
	top_rsts = devm_reset_control_array_get_shared(priv->dev);
	if (IS_ERR(top_rsts))
		return dev_err_probe(priv->dev, PTR_ERR(top_rsts),
				     "failed to get top resets\n");

	return reset_control_deassert(top_rsts);
}

#ifdef CONFIG_PM
static int zm7110_ispcrg_suspend(struct device *dev)
{
	struct zm7110_top_sysclk *top = dev_get_drvdata(dev);

	clk_bulk_disable_unprepare(top->top_clks_num, top->top_clks);

	return 0;
}

static int zm7110_ispcrg_resume(struct device *dev)
{
	struct zm7110_top_sysclk *top = dev_get_drvdata(dev);

	return clk_bulk_prepare_enable(top->top_clks_num, top->top_clks);
}

static const struct dev_pm_ops zm7110_ispcrg_pm_ops = {
	RUNTIME_PM_OPS(zm7110_ispcrg_suspend, zm7110_ispcrg_resume, NULL)
};
#endif

static int zm7110_ispcrg_probe(struct platform_device *pdev)
{
	struct zm71x0_clk_priv *priv;
	struct zm7110_top_sysclk *top;
	unsigned int idx;
	int ret;

	priv = devm_kzalloc(&pdev->dev,
			    struct_size(priv, reg, ZM7110_ISPCLK_END),
			    GFP_KERNEL);
	if (!priv)
		return -ENOMEM;

	top = devm_kzalloc(&pdev->dev, sizeof(*top), GFP_KERNEL);
	if (!top)
		return -ENOMEM;

	spin_lock_init(&priv->rmw_lock);
	priv->num_reg = ZM7110_ISPCLK_END;
	priv->dev = &pdev->dev;
	priv->base = devm_platform_ioremap_resource(pdev, 0);
	if (IS_ERR(priv->base))
		return PTR_ERR(priv->base);

	top->top_clks = zm7110_isp_top_clks;
	top->top_clks_num = ARRAY_SIZE(zm7110_isp_top_clks);
	ret = devm_clk_bulk_get(priv->dev, top->top_clks_num, top->top_clks);
	if (ret)
		return dev_err_probe(priv->dev, ret, "failed to get main clocks\n");
	dev_set_drvdata(priv->dev, top);

	/* enable power domain and clocks */
	pm_runtime_enable(priv->dev);
	ret = pm_runtime_resume_and_get(priv->dev);
	if (ret < 0) {
		pm_runtime_disable(priv->dev);
		return dev_err_probe(priv->dev, ret, "failed to turn on power\n");
	}

	ret = zm7110_isp_top_rst_init(priv);
	if (ret)
		goto err_exit;

	for (idx = 0; idx < ZM7110_ISPCLK_END; idx++) {
		u32 max = zm7110_ispclk_data[idx].max;
		struct clk_parent_data parents[4] = {};
		struct clk_init_data init = {
			.name = zm7110_ispclk_data[idx].name,
			.ops = starsix_zm71x0_clk_ops(max),
			.parent_data = parents,
			.num_parents =
				((max & ZM71X0_CLK_MUX_MASK) >> ZM71X0_CLK_MUX_SHIFT) + 1,
			.flags = zm7110_ispclk_data[idx].flags,
		};
		struct zm71x0_clk *clk = &priv->reg[idx];
		unsigned int i;
		const char *fw_name[ZM7110_ISPCLK_EXT_END - ZM7110_ISPCLK_END] = {
			"isp_top_core",
			"isp_top_axi",
			"noc_bus_isp_axi",
			"dvp_clk"
		};

		for (i = 0; i < init.num_parents; i++) {
			unsigned int pidx = zm7110_ispclk_data[idx].parents[i];

			if (pidx < ZM7110_ISPCLK_END)
				parents[i].hw = &priv->reg[pidx].hw;
			else
				parents[i].fw_name = fw_name[pidx - ZM7110_ISPCLK_END];
		}

		clk->hw.init = &init;
		clk->idx = idx;
		clk->max_div = max & ZM71X0_CLK_DIV_MASK;

		ret = devm_clk_hw_register(&pdev->dev, &clk->hw);
		if (ret)
			goto err_exit;
	}

	ret = devm_of_clk_add_hw_provider(&pdev->dev, zm71x0_clk_get, priv);
	if (ret)
		goto err_exit;

	ret = zm7110_reset_controller_register(priv, "rst-isp", 3);
	if (ret)
		goto err_exit;

	return 0;

err_exit:
	pm_runtime_put_sync(priv->dev);
	pm_runtime_disable(priv->dev);
	return ret;
}

static void zm7110_ispcrg_remove(struct platform_device *pdev)
{
	pm_runtime_put_sync(&pdev->dev);
	pm_runtime_disable(&pdev->dev);
}

static const struct of_device_id zm7110_ispcrg_match[] = {
	{ .compatible = "starsix,zm7110-ispcrg" },
	{ /* sentinel */ }
};
MODULE_DEVICE_TABLE(of, zm7110_ispcrg_match);

static struct platform_driver zm7110_ispcrg_driver = {
	.probe = zm7110_ispcrg_probe,
	.remove = zm7110_ispcrg_remove,
	.driver = {
		.name = "clk-starsix-zm7110-isp",
		.of_match_table = zm7110_ispcrg_match,
		.pm = pm_ptr(&zm7110_ispcrg_pm_ops),
	},
};
module_platform_driver(zm7110_ispcrg_driver);

MODULE_AUTHOR("Xingyu Wu <xingyu.wu@starsixtech.com>");
MODULE_DESCRIPTION("Starsix ZM7110 Image-Signal-Process clock driver");
MODULE_LICENSE("GPL");
