// SPDX-License-Identifier: GPL-2.0
/*
 * Cryptographic API.
 *
 * Support for Starsix hardware cryptographic engine.
 * Copyright (c) 2022 Starsix Technology
 *
 */

#include <crypto/engine.h>
#include "zm7110-cryp.h"
#include <linux/clk.h>
#include <linux/completion.h>
#include <linux/err.h>
#include <linux/interrupt.h>
#include <linux/iopoll.h>
#include <linux/kernel.h>
#include <linux/mod_devicetable.h>
#include <linux/module.h>
#include <linux/platform_device.h>
#include <linux/pm_runtime.h>
#include <linux/reset.h>
#include <linux/spinlock.h>

#define DRIVER_NAME             "zm7110-crypto"

struct starsix_dev_list {
	struct list_head        dev_list;
	spinlock_t              lock; /* protect dev_list */
};

static struct starsix_dev_list dev_list = {
	.dev_list = LIST_HEAD_INIT(dev_list.dev_list),
	.lock     = __SPIN_LOCK_UNLOCKED(dev_list.lock),
};

struct starsix_cryp_dev *starsix_cryp_find_dev(struct starsix_cryp_ctx *ctx)
{
	struct starsix_cryp_dev *cryp = NULL, *tmp;

	spin_lock_bh(&dev_list.lock);
	if (!ctx->cryp) {
		list_for_each_entry(tmp, &dev_list.dev_list, list) {
			cryp = tmp;
			break;
		}
		ctx->cryp = cryp;
	} else {
		cryp = ctx->cryp;
	}

	spin_unlock_bh(&dev_list.lock);

	return cryp;
}

static u16 side_chan;
module_param(side_chan, ushort, 0);
MODULE_PARM_DESC(side_chan, "Enable side channel mitigation for AES module.\n"
			    "Enabling this feature will reduce speed performance.\n"
			    " 0 - Disabled\n"
			    " other - Enabled");

static int starsix_dma_init(struct starsix_cryp_dev *cryp)
{
	dma_cap_mask_t mask;

	dma_cap_zero(mask);
	dma_cap_set(DMA_SLAVE, mask);

	cryp->tx = dma_request_chan(cryp->dev, "tx");
	if (IS_ERR(cryp->tx))
		return dev_err_probe(cryp->dev, PTR_ERR(cryp->tx),
				     "Error requesting tx dma channel.\n");

	cryp->rx = dma_request_chan(cryp->dev, "rx");
	if (IS_ERR(cryp->rx)) {
		dma_release_channel(cryp->tx);
		return dev_err_probe(cryp->dev, PTR_ERR(cryp->rx),
				     "Error requesting rx dma channel.\n");
	}

	return 0;
}

static void starsix_dma_cleanup(struct starsix_cryp_dev *cryp)
{
	dma_release_channel(cryp->tx);
	dma_release_channel(cryp->rx);
}

static int starsix_cryp_probe(struct platform_device *pdev)
{
	struct starsix_cryp_dev *cryp;
	struct resource *res;
	int ret;

	cryp = devm_kzalloc(&pdev->dev, sizeof(*cryp), GFP_KERNEL);
	if (!cryp)
		return -ENOMEM;

	platform_set_drvdata(pdev, cryp);
	cryp->dev = &pdev->dev;

	cryp->base = devm_platform_get_and_ioremap_resource(pdev, 0, &res);
	if (IS_ERR(cryp->base))
		return dev_err_probe(&pdev->dev, PTR_ERR(cryp->base),
				     "Error remapping memory for platform device\n");

	cryp->phys_base = res->start;
	cryp->dma_maxburst = 32;
	cryp->side_chan = side_chan;

	cryp->hclk = devm_clk_get(&pdev->dev, "hclk");
	if (IS_ERR(cryp->hclk))
		return dev_err_probe(&pdev->dev, PTR_ERR(cryp->hclk),
				     "Error getting hardware reference clock\n");

	cryp->ahb = devm_clk_get(&pdev->dev, "ahb");
	if (IS_ERR(cryp->ahb))
		return dev_err_probe(&pdev->dev, PTR_ERR(cryp->ahb),
				     "Error getting ahb reference clock\n");

	cryp->rst = devm_reset_control_get_shared(cryp->dev, NULL);
	if (IS_ERR(cryp->rst))
		return dev_err_probe(&pdev->dev, PTR_ERR(cryp->rst),
				     "Error getting hardware reset line\n");

	ret = clk_prepare_enable(cryp->hclk);
	if (ret)
		return dev_err_probe(&pdev->dev, ret,
				     "Error enabling hardware reference clock\n");

	ret = clk_prepare_enable(cryp->ahb);
	if (ret) {
		clk_disable_unprepare(cryp->hclk);
		return dev_err_probe(&pdev->dev, ret,
				     "Error enabling ahb reference clock\n");
	}

	ret = reset_control_deassert(cryp->rst);
	if (ret) {
		/*
		 * Shared deassert increments deassert_count before
		 * ops->deassert can fail (-ETIMEDOUT on zm71x0 poll);
		 * assert rebalances the shared count. No exclusive/pulse.
		 */
		reset_control_assert(cryp->rst);
		clk_disable_unprepare(cryp->ahb);
		clk_disable_unprepare(cryp->hclk);
		return dev_err_probe(&pdev->dev, ret,
				     "Error deasserting hardware reset line\n");
	}

	spin_lock(&dev_list.lock);
	list_add(&cryp->list, &dev_list.dev_list);
	spin_unlock(&dev_list.lock);

	ret = starsix_dma_init(cryp);
	if (ret)
		goto err_dma_init;

	/* Initialize crypto engine */
	cryp->engine = crypto_engine_alloc_init(&pdev->dev, 1);
	if (!cryp->engine) {
		ret = -ENOMEM;
		goto err_engine;
	}

	ret = crypto_engine_start(cryp->engine);
	if (ret)
		goto err_engine_start;

	ret = starsix_aes_register_algs();
	if (ret)
		goto err_engine_start;

	ret = starsix_hash_register_algs();
	if (ret)
		goto err_algs_hash;

	ret = starsix_rsa_register_algs();
	if (ret)
		goto err_algs_rsa;

	return 0;

err_algs_rsa:
	starsix_hash_unregister_algs();
err_algs_hash:
	starsix_aes_unregister_algs();
err_engine_start:
	crypto_engine_exit(cryp->engine);
err_engine:
	starsix_dma_cleanup(cryp);
err_dma_init:
	spin_lock(&dev_list.lock);
	list_del(&cryp->list);
	spin_unlock(&dev_list.lock);

	clk_disable_unprepare(cryp->hclk);
	clk_disable_unprepare(cryp->ahb);
	reset_control_assert(cryp->rst);

	return ret;
}

static void starsix_cryp_remove(struct platform_device *pdev)
{
	struct starsix_cryp_dev *cryp = platform_get_drvdata(pdev);

	starsix_aes_unregister_algs();
	starsix_hash_unregister_algs();
	starsix_rsa_unregister_algs();

	crypto_engine_exit(cryp->engine);

	starsix_dma_cleanup(cryp);

	spin_lock(&dev_list.lock);
	list_del(&cryp->list);
	spin_unlock(&dev_list.lock);

	clk_disable_unprepare(cryp->hclk);
	clk_disable_unprepare(cryp->ahb);
	reset_control_assert(cryp->rst);
}

static const struct of_device_id starsix_dt_ids[] __maybe_unused = {
	{ .compatible = "starsix,zm7110-crypto", .data = NULL },
	{},
};
MODULE_DEVICE_TABLE(of, starsix_dt_ids);

static struct platform_driver starsix_cryp_driver = {
	.probe  = starsix_cryp_probe,
	.remove = starsix_cryp_remove,
	.driver = {
		.name           = DRIVER_NAME,
		.of_match_table = starsix_dt_ids,
	},
};

module_platform_driver(starsix_cryp_driver);

MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("Starsix ZM7110 Cryptographic Module");
