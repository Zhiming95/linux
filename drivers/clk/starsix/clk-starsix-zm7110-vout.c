// SPDX-License-Identifier: GPL-2.0
/*
 * Starsix ZM7110 Video-Output Clock Driver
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
#define ZM7110_VOUTCLK_VOUT_SRC			(ZM7110_VOUTCLK_END + 0)
#define ZM7110_VOUTCLK_VOUT_TOP_AHB		(ZM7110_VOUTCLK_END + 1)
#define ZM7110_VOUTCLK_VOUT_TOP_AXI		(ZM7110_VOUTCLK_END + 2)
#define ZM7110_VOUTCLK_VOUT_TOP_HDMITX0_MCLK	(ZM7110_VOUTCLK_END + 3)
#define ZM7110_VOUTCLK_I2STX0_BCLK		(ZM7110_VOUTCLK_END + 4)
#define ZM7110_VOUTCLK_HDMITX0_PIXELCLK		(ZM7110_VOUTCLK_END + 5)
#define ZM7110_VOUTCLK_EXT_END			(ZM7110_VOUTCLK_END + 6)

static struct clk_bulk_data zm7110_vout_top_clks[] = {
	{ .id = "vout_src" },
	{ .id = "vout_top_ahb" }
};

static const struct zm71x0_clk_data zm7110_voutclk_data[] = {
	/* divider */
	ZM71X0__DIV(ZM7110_VOUTCLK_APB, "apb", 8, ZM7110_VOUTCLK_VOUT_TOP_AHB),
	ZM71X0__DIV(ZM7110_VOUTCLK_DC8200_PIX, "dc8200_pix", 63, ZM7110_VOUTCLK_VOUT_SRC),
	ZM71X0__DIV(ZM7110_VOUTCLK_DSI_SYS, "dsi_sys", 31, ZM7110_VOUTCLK_VOUT_SRC),
	ZM71X0__DIV(ZM7110_VOUTCLK_TX_ESC, "tx_esc", 31, ZM7110_VOUTCLK_VOUT_TOP_AHB),
	/* dc8200 */
	ZM71X0_GATE(ZM7110_VOUTCLK_DC8200_AXI, "dc8200_axi", 0, ZM7110_VOUTCLK_VOUT_TOP_AXI),
	ZM71X0_GATE(ZM7110_VOUTCLK_DC8200_CORE, "dc8200_core", 0, ZM7110_VOUTCLK_VOUT_TOP_AXI),
	ZM71X0_GATE(ZM7110_VOUTCLK_DC8200_AHB, "dc8200_ahb", 0, ZM7110_VOUTCLK_VOUT_TOP_AHB),
	ZM71X0_GMUX(ZM7110_VOUTCLK_DC8200_PIX0, "dc8200_pix0", 0, 2,
		    ZM7110_VOUTCLK_DC8200_PIX,
		    ZM7110_VOUTCLK_HDMITX0_PIXELCLK),
	ZM71X0_GMUX(ZM7110_VOUTCLK_DC8200_PIX1, "dc8200_pix1", 0, 2,
		    ZM7110_VOUTCLK_DC8200_PIX,
		    ZM7110_VOUTCLK_HDMITX0_PIXELCLK),
	/* LCD */
	ZM71X0_GMUX(ZM7110_VOUTCLK_DOM_VOUT_TOP_LCD, "dom_vout_top_lcd", 0, 2,
		    ZM7110_VOUTCLK_DC8200_PIX0,
		    ZM7110_VOUTCLK_DC8200_PIX1),
	/* dsiTx */
	ZM71X0_GATE(ZM7110_VOUTCLK_DSITX_APB, "dsiTx_apb", 0, ZM7110_VOUTCLK_DSI_SYS),
	ZM71X0_GATE(ZM7110_VOUTCLK_DSITX_SYS, "dsiTx_sys", 0, ZM7110_VOUTCLK_DSI_SYS),
	ZM71X0_GMUX(ZM7110_VOUTCLK_DSITX_DPI, "dsiTx_dpi", 0, 2,
		    ZM7110_VOUTCLK_DC8200_PIX,
		    ZM7110_VOUTCLK_HDMITX0_PIXELCLK),
	ZM71X0_GATE(ZM7110_VOUTCLK_DSITX_TXESC, "dsiTx_txesc", 0, ZM7110_VOUTCLK_TX_ESC),
	/* mipitx DPHY */
	ZM71X0_GATE(ZM7110_VOUTCLK_MIPITX_DPHY_TXESC, "mipitx_dphy_txesc", 0,
		    ZM7110_VOUTCLK_TX_ESC),
	/* hdmi */
	ZM71X0_GATE(ZM7110_VOUTCLK_HDMI_TX_MCLK, "hdmi_tx_mclk", 0,
		    ZM7110_VOUTCLK_VOUT_TOP_HDMITX0_MCLK),
	ZM71X0_GATE(ZM7110_VOUTCLK_HDMI_TX_BCLK, "hdmi_tx_bclk", 0,
		    ZM7110_VOUTCLK_I2STX0_BCLK),
	ZM71X0_GATE(ZM7110_VOUTCLK_HDMI_TX_SYS, "hdmi_tx_sys", 0, ZM7110_VOUTCLK_APB),
};

static int zm7110_vout_top_rst_init(struct zm71x0_clk_priv *priv)
{
	struct reset_control *top_rst;

	/* The reset should be shared and other Vout modules will use its. */
	top_rst = devm_reset_control_get_shared(priv->dev, NULL);
	if (IS_ERR(top_rst))
		return dev_err_probe(priv->dev, PTR_ERR(top_rst), "failed to get top reset\n");

	return reset_control_deassert(top_rst);
}

#ifdef CONFIG_PM
static int zm7110_voutcrg_suspend(struct device *dev)
{
	struct zm7110_top_sysclk *top = dev_get_drvdata(dev);

	clk_bulk_disable_unprepare(top->top_clks_num, top->top_clks);

	return 0;
}

static int zm7110_voutcrg_resume(struct device *dev)
{
	struct zm7110_top_sysclk *top = dev_get_drvdata(dev);

	return clk_bulk_prepare_enable(top->top_clks_num, top->top_clks);
}

static const struct dev_pm_ops zm7110_voutcrg_pm_ops = {
	RUNTIME_PM_OPS(zm7110_voutcrg_suspend, zm7110_voutcrg_resume, NULL)
};
#endif

static int zm7110_voutcrg_probe(struct platform_device *pdev)
{
	struct zm71x0_clk_priv *priv;
	struct zm7110_top_sysclk *top;
	unsigned int idx;
	int ret;

	priv = devm_kzalloc(&pdev->dev,
			    struct_size(priv, reg, ZM7110_VOUTCLK_END),
			    GFP_KERNEL);
	if (!priv)
		return -ENOMEM;

	top = devm_kzalloc(&pdev->dev, sizeof(*top), GFP_KERNEL);
	if (!top)
		return -ENOMEM;

	spin_lock_init(&priv->rmw_lock);
	priv->num_reg = ZM7110_VOUTCLK_END;
	priv->dev = &pdev->dev;
	priv->base = devm_platform_ioremap_resource(pdev, 0);
	if (IS_ERR(priv->base))
		return PTR_ERR(priv->base);

	top->top_clks = zm7110_vout_top_clks;
	top->top_clks_num = ARRAY_SIZE(zm7110_vout_top_clks);
	ret = devm_clk_bulk_get(priv->dev, top->top_clks_num, top->top_clks);
	if (ret)
		return dev_err_probe(priv->dev, ret, "failed to get top clocks\n");
	dev_set_drvdata(priv->dev, top);

	/* enable power domain and clocks */
	pm_runtime_enable(priv->dev);
	ret = pm_runtime_resume_and_get(priv->dev);
	if (ret < 0) {
		pm_runtime_disable(priv->dev);
		return dev_err_probe(priv->dev, ret, "failed to turn on power\n");
	}

	ret = zm7110_vout_top_rst_init(priv);
	if (ret)
		goto err_exit;

	for (idx = 0; idx < ZM7110_VOUTCLK_END; idx++) {
		u32 max = zm7110_voutclk_data[idx].max;
		struct clk_parent_data parents[4] = {};
		struct clk_init_data init = {
			.name = zm7110_voutclk_data[idx].name,
			.ops = starsix_zm71x0_clk_ops(max),
			.parent_data = parents,
			.num_parents =
				((max & ZM71X0_CLK_MUX_MASK) >> ZM71X0_CLK_MUX_SHIFT) + 1,
			.flags = zm7110_voutclk_data[idx].flags,
		};
		struct zm71x0_clk *clk = &priv->reg[idx];
		unsigned int i;
		const char *fw_name[ZM7110_VOUTCLK_EXT_END - ZM7110_VOUTCLK_END] = {
			"vout_src",
			"vout_top_ahb",
			"vout_top_axi",
			"vout_top_hdmitx0_mclk",
			"i2stx0_bclk",
			"hdmitx0_pixelclk"
		};

		for (i = 0; i < init.num_parents; i++) {
			unsigned int pidx = zm7110_voutclk_data[idx].parents[i];

			if (pidx < ZM7110_VOUTCLK_END)
				parents[i].hw = &priv->reg[pidx].hw;
			else if (pidx < ZM7110_VOUTCLK_EXT_END)
				parents[i].fw_name = fw_name[pidx - ZM7110_VOUTCLK_END];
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

	ret = zm7110_reset_controller_register(priv, "rst-vo", 4);
	if (ret)
		goto err_exit;

	return 0;

err_exit:
	pm_runtime_put_sync(priv->dev);
	pm_runtime_disable(priv->dev);
	return ret;
}

static void zm7110_voutcrg_remove(struct platform_device *pdev)
{
	pm_runtime_put_sync(&pdev->dev);
	pm_runtime_disable(&pdev->dev);
}

static const struct of_device_id zm7110_voutcrg_match[] = {
	{ .compatible = "starsix,zm7110-voutcrg" },
	{ /* sentinel */ }
};
MODULE_DEVICE_TABLE(of, zm7110_voutcrg_match);

static struct platform_driver zm7110_voutcrg_driver = {
	.probe = zm7110_voutcrg_probe,
	.remove = zm7110_voutcrg_remove,
	.driver = {
		.name = "clk-starsix-zm7110-vout",
		.of_match_table = zm7110_voutcrg_match,
		.pm = pm_ptr(&zm7110_voutcrg_pm_ops),
	},
};
module_platform_driver(zm7110_voutcrg_driver);

MODULE_AUTHOR("Xingyu Wu <xingyu.wu@starsixtech.com>");
MODULE_DESCRIPTION("Starsix ZM7110 Video-Output clock driver");
MODULE_LICENSE("GPL");
