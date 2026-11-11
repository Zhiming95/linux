// SPDX-License-Identifier: GPL-2.0
/*
 * TRNG driver for the Starsix ZM7110 SoC
 *
 * Copyright (C) 2022 Starsix Technology Co., Ltd.
 *
 * S31 lifecycle notes:
 *  - one generation publishes at most one consumable sample; ready is an
 *    explicit state under IRQ-safe lock, not a sticky completion_done flag
 *  - a late IRQ cannot republish a sample that was already claimed
 *  - only the ISR ingests ISTAT (LOCKUP first) and publishes op/complete
 *    under write_lock; process reads never raw-ack ISTAT
 *  - cmd_err check/publish and CTRL ownership take use the same lock
 *  - wait=false never sleeps (no recover/synchronize_irq/reseed wait); an
 *    already pending generation reports 0 rather than -EBUSY or a sleep
 *  - blocking read waits an existing nonblocking pending generation once,
 *    and on timeout turns a persistent fault under the ownership lock
 *  - wait timeout publishes a persistent fault; recovery never issues CTRL
 *    until real STAT idle after IRQ mask/drain
 *  - remove skips MMIO when runtime resume fails; successful get is paired
 *    with put_noidle before PM disable; IRQ is freed before clocks gate
 *  - probe masks IE while clocks are valid before request_irq
 *  - CTRL NOP is never treated as a proven abort; MODE is RMW
 *
 * Register map follows the sibling JH7110 TRNG IP and the fixed-master
 * reference; no unverified reset/register semantics are introduced.
 */

#include <linux/clk.h>
#include <linux/completion.h>
#include <linux/err.h>
#include <linux/hw_random.h>
#include <linux/interrupt.h>
#include <linux/io.h>
#include <linux/iopoll.h>
#include <linux/module.h>
#include <linux/of.h>
#include <linux/platform_device.h>
#include <linux/pm_runtime.h>
#include <linux/reset.h>
#include <linux/spinlock.h>

/* trng register offset */
#define STARSIX_CTRL			0x00
#define STARSIX_STAT			0x04
#define STARSIX_MODE			0x08
#define STARSIX_SMODE			0x0C
#define STARSIX_IE			0x10
#define STARSIX_ISTAT			0x14
#define STARSIX_RAND0			0x20
#define STARSIX_RAND7			0x3C
#define STARSIX_AUTO_RQSTS		0x60
#define STARSIX_AUTO_AGE		0x64

/* CTRL CMD */
#define STARSIX_CTRL_EXEC_NOP		0x0
#define STARSIX_CTRL_GENE_RANDNUM	0x1
#define STARSIX_CTRL_EXEC_RANDRESEED	0x2

/* STAT */
#define STARSIX_STAT_R256		BIT(3)
#define STARSIX_STAT_SEEDED		BIT(9)
#define STARSIX_STAT_RAND_GENERATING	BIT(30)
#define STARSIX_STAT_RAND_SEEDING	BIT(31)

/* MODE */
#define STARSIX_MODE_R256		BIT(3)

/* IE */
#define STARSIX_IE_RAND_RDY_EN		BIT(0)
#define STARSIX_IE_SEED_DONE_EN		BIT(1)
#define STARSIX_IE_LFSR_LOCKUP_EN	BIT(4)
#define STARSIX_IE_GLBL_EN		BIT(31)

#define STARSIX_IE_ALL			(STARSIX_IE_GLBL_EN | \
					 STARSIX_IE_RAND_RDY_EN | \
					 STARSIX_IE_SEED_DONE_EN | \
					 STARSIX_IE_LFSR_LOCKUP_EN)

/* ISTAT */
#define STARSIX_ISTAT_RAND_RDY		BIT(0)
#define STARSIX_ISTAT_SEED_DONE	BIT(1)
#define STARSIX_ISTAT_LFSR_LOCKUP	BIT(4)

#define STARSIX_RAND_LEN		sizeof(u32)
/* R256 mode yields 8 × 32-bit RAND registers */
#define STARSIX_RAND_CHUNK		(STARSIX_RAND_LEN * 8)

/* One command/sample lifetime in process context (hwrng reading_mutex). */
#define STARSIX_CMD_TIMEOUT_US		1000

#define to_trng(p)			container_of(p, struct starsix_trng, rng)

/*
 * Command/sample ownership. Only one generation is in flight at a time.
 * GENE_PENDING → SAMPLE_READY (ISR only, LOCKUP priority) →
 * IDLE on a single claim. RESEED uses SEED_PENDING and never publishes
 * a sample. A late IRQ for an already-claimed generation is ignored.
 */
enum starsix_trng_op {
	STARSIX_TRNG_IDLE = 0,
	STARSIX_TRNG_GENE_PENDING,
	STARSIX_TRNG_SEED_PENDING,
	STARSIX_TRNG_SAMPLE_READY,
};

struct starsix_trng {
	struct device		*dev;
	void __iomem		*base;
	struct clk		*hclk;
	struct clk		*ahb;
	struct reset_control	*rst;
	int			irq;
	struct hwrng		rng;
	struct completion	random_done;
	struct completion	reseed_done;
	/*
	 * Serializes CTRL writes, op/sample state, cmd_err, and the
	 * ISTAT/W1C/complete publication path. Full command sequencing and
	 * fault recovery run in process context (hwrng core reading_mutex).
	 * Never held across sleeping wait/synchronize_irq.
	 */
	spinlock_t		write_lock;
	enum starsix_trng_op	op;
	/*
	 * Published under write_lock (ISR or recovery path). Never cleared
	 * by a new command; cleared only after ordered recovery succeeds.
	 */
	int			cmd_err;
	bool			clocks_enabled;
	bool			rng_selected;
};

static u16 autoreq;
module_param(autoreq, ushort, 0);
MODULE_PARM_DESC(autoreq, "Auto-reseeding after random number requests by host reaches specified counter:\n"
			 " 0 - disable counter\n"
			 " other - reload value for internal counter");

static u16 autoage;
module_param(autoage, ushort, 0);
MODULE_PARM_DESC(autoage, "Auto-reseeding after specified timer countdowns to 0:\n"
			 " 0 - disable timer\n"
			 " other - reload value for internal timer");

static int starsix_trng_clk_enable(struct starsix_trng *trng)
{
	int ret;

	ret = clk_prepare_enable(trng->hclk);
	if (ret)
		return ret;

	ret = clk_prepare_enable(trng->ahb);
	if (ret) {
		clk_disable_unprepare(trng->hclk);
		return ret;
	}

	trng->clocks_enabled = true;
	return 0;
}

static void starsix_trng_clk_disable(struct starsix_trng *trng)
{
	if (!trng->clocks_enabled)
		return;

	clk_disable_unprepare(trng->ahb);
	clk_disable_unprepare(trng->hclk);
	trng->clocks_enabled = false;
}

static int starsix_trng_wait_idle(struct starsix_trng *trng)
{
	u32 stat;

	return readl_relaxed_poll_timeout(trng->base + STARSIX_STAT, stat,
					  !(stat & (STARSIX_STAT_RAND_GENERATING |
						    STARSIX_STAT_RAND_SEEDING)),
					  10, 100000);
}

static void starsix_trng_istat_clear(struct starsix_trng *trng)
{
	u32 data = readl(trng->base + STARSIX_ISTAT);

	writel(data, trng->base + STARSIX_ISTAT);
}

static void starsix_trng_ie_mask(struct starsix_trng *trng)
{
	writel(0, trng->base + STARSIX_IE);
}

/* Preserve all MODE bits except force R256 (reference RMW). */
static void starsix_trng_mode_r256(struct starsix_trng *trng)
{
	u32 mode = readl(trng->base + STARSIX_MODE);

	mode |= STARSIX_MODE_R256;
	writel(mode, trng->base + STARSIX_MODE);
}

static int starsix_trng_cmd_err_get(struct starsix_trng *trng)
{
	unsigned long flags;
	int err;

	spin_lock_irqsave(&trng->write_lock, flags);
	err = trng->cmd_err;
	spin_unlock_irqrestore(&trng->write_lock, flags);
	return err;
}

static void starsix_trng_cmd_err_set(struct starsix_trng *trng, int err)
{
	unsigned long flags;

	spin_lock_irqsave(&trng->write_lock, flags);
	trng->cmd_err = err;
	spin_unlock_irqrestore(&trng->write_lock, flags);
}

/*
 * Issue one CTRL command. write_lock serializes cmd_err check, op state,
 * and the CTRL write so a fault cannot race in between the check and the
 * ownership transition.
 *
 * wait=false never sleeps: it only starts GENE/RESEED and returns -EAGAIN.
 * cmd_err is not cleared here: a pending fault remains until recovery.
 */
static int starsix_trng_cmd(struct starsix_trng *trng, u32 cmd, bool wait)
{
	struct completion *done;
	enum starsix_trng_op next;
	unsigned long timeout;
	int err;

	switch (cmd) {
	case STARSIX_CTRL_GENE_RANDNUM:
		done = &trng->random_done;
		next = STARSIX_TRNG_GENE_PENDING;
		break;
	case STARSIX_CTRL_EXEC_RANDRESEED:
		done = &trng->reseed_done;
		next = STARSIX_TRNG_SEED_PENDING;
		break;
	default:
		return -EINVAL;
	}

	spin_lock_irq(&trng->write_lock);
	err = trng->cmd_err;
	if (err) {
		spin_unlock_irq(&trng->write_lock);
		return err;
	}
	if (trng->op != STARSIX_TRNG_IDLE) {
		spin_unlock_irq(&trng->write_lock);
		return -EBUSY;
	}
	reinit_completion(done);
	trng->op = next;
	writel(cmd, trng->base + STARSIX_CTRL);
	spin_unlock_irq(&trng->write_lock);

	if (!wait)
		return -EAGAIN;

	timeout = usecs_to_jiffies(STARSIX_CMD_TIMEOUT_US);
	if (!wait_for_completion_timeout(done, timeout)) {
		/*
		 * Timeout: keep a persistent fault under the ownership lock
		 * so the next command cannot overwrite still-busy hardware.
		 * A late IRQ sees cmd_err/fault ownership and cannot publish
		 * a new generation for the caller that already moved on.
		 */
		spin_lock_irq(&trng->write_lock);
		if (trng->op == next)
			trng->op = STARSIX_TRNG_IDLE;
		if (!trng->cmd_err)
			trng->cmd_err = -EIO;
		spin_unlock_irq(&trng->write_lock);
		return -ETIMEDOUT;
	}

	spin_lock_irq(&trng->write_lock);
	err = trng->cmd_err;
	spin_unlock_irq(&trng->write_lock);
	return err ? err : 0;
}

/*
 * Claim at most one ready sample. Clears SAMPLE_READY so the next read
 * must generate anew. Also drops sticky completion state.
 */
static bool starsix_trng_claim_ready(struct starsix_trng *trng)
{
	unsigned long flags;
	bool ready = false;

	spin_lock_irqsave(&trng->write_lock, flags);
	if (trng->op == STARSIX_TRNG_SAMPLE_READY) {
		trng->op = STARSIX_TRNG_IDLE;
		ready = true;
		reinit_completion(&trng->random_done);
		/* Residual sticky RDY under the same ownership lock. */
		writel(STARSIX_ISTAT_RAND_RDY, trng->base + STARSIX_ISTAT);
	}
	spin_unlock_irqrestore(&trng->write_lock, flags);

	return ready;
}

/* Snapshot op under write_lock. Process never ingests ISTAT. */
static enum starsix_trng_op starsix_trng_op_get(struct starsix_trng *trng)
{
	unsigned long flags;
	enum starsix_trng_op op;

	spin_lock_irqsave(&trng->write_lock, flags);
	op = trng->op;
	spin_unlock_irqrestore(&trng->write_lock, flags);

	return op;
}

/*
 * Ordered fault recovery in process context only (sleeping allowed).
 * Masks IRQ, drains any in-flight ISR, waits for real STAT idle, drains
 * stale ISTAT/completions/ownership, then reseeds. NOP is never used as
 * an abort. Clears cmd_err only after a successful reseed.
 */
static int starsix_trng_recover(struct starsix_trng *trng)
{
	unsigned long flags;
	int ret;

	starsix_trng_ie_mask(trng);
	synchronize_irq(trng->irq);

	ret = starsix_trng_wait_idle(trng);
	if (ret) {
		/* Hardware still busy: keep the fault; do not issue CTRL. */
		spin_lock_irqsave(&trng->write_lock, flags);
		trng->cmd_err = -EIO;
		spin_unlock_irqrestore(&trng->write_lock, flags);
		return -EIO;
	}

	starsix_trng_istat_clear(trng);

	spin_lock_irqsave(&trng->write_lock, flags);
	trng->op = STARSIX_TRNG_IDLE;
	reinit_completion(&trng->random_done);
	reinit_completion(&trng->reseed_done);
	trng->cmd_err = 0;
	spin_unlock_irqrestore(&trng->write_lock, flags);

	starsix_trng_mode_r256(trng);
	writel(STARSIX_IE_ALL, trng->base + STARSIX_IE);

	ret = starsix_trng_cmd(trng, STARSIX_CTRL_EXEC_RANDRESEED, true);
	if (ret)
		goto fail;

	if (!(readl(trng->base + STARSIX_STAT) & STARSIX_STAT_SEEDED)) {
		ret = -EIO;
		goto fail;
	}

	return 0;

fail:
	starsix_trng_ie_mask(trng);
	synchronize_irq(trng->irq);
	starsix_trng_cmd_err_set(trng, ret);
	return ret;
}

static int starsix_trng_init(struct hwrng *rng)
{
	struct starsix_trng *trng = to_trng(rng);
	unsigned long flags;
	int ret;

	ret = pm_runtime_resume_and_get(trng->dev);
	if (ret)
		return ret;

	/*
	 * Quiesce any stale hardware/IRQ before clearing ownership.
	 * reset_deassert alone does not imply idle.
	 */
	starsix_trng_ie_mask(trng);
	synchronize_irq(trng->irq);

	ret = starsix_trng_wait_idle(trng);
	if (ret)
		goto err_pm;

	starsix_trng_istat_clear(trng);

	spin_lock_irqsave(&trng->write_lock, flags);
	trng->op = STARSIX_TRNG_IDLE;
	reinit_completion(&trng->random_done);
	reinit_completion(&trng->reseed_done);
	trng->cmd_err = 0;
	spin_unlock_irqrestore(&trng->write_lock, flags);

	/* setup Auto Request/Age register */
	writel(autoage, trng->base + STARSIX_AUTO_AGE);
	writel(autoreq, trng->base + STARSIX_AUTO_RQSTS);

	writel(STARSIX_IE_ALL, trng->base + STARSIX_IE);

	/* force R256 mode; preserve other MODE bits */
	starsix_trng_mode_r256(trng);

	ret = starsix_trng_cmd(trng, STARSIX_CTRL_EXEC_RANDRESEED, true);
	if (ret)
		goto err_pm;

	/* refuse init if hardware did not report seeded */
	if (!(readl(trng->base + STARSIX_STAT) & STARSIX_STAT_SEEDED)) {
		ret = -EIO;
		goto err_pm;
	}

	trng->rng_selected = true;
	return 0;

err_pm:
	/* No NOP: not a proven abort. Mask and drain only. */
	starsix_trng_ie_mask(trng);
	synchronize_irq(trng->irq);
	pm_runtime_put(trng->dev);
	return ret;
}

/*
 * Sole ISTAT ingestion path. ISTAT/W1C/op/complete stay in one IRQ-safe
 * critical section with LOCKUP first. Never issue CTRL from the ISR.
 * Never hold write_lock across a sleeping helper.
 */
static irqreturn_t starsix_trng_irq(int irq, void *priv)
{
	struct starsix_trng *trng = priv;
	unsigned long flags;
	u32 status;

	spin_lock_irqsave(&trng->write_lock, flags);

	status = readl(trng->base + STARSIX_ISTAT);

	/*
	 * Lockup first: publish the fault and wake waiters before any
	 * normal completion path.
	 */
	if (status & STARSIX_ISTAT_LFSR_LOCKUP) {
		writel(STARSIX_ISTAT_LFSR_LOCKUP, trng->base + STARSIX_ISTAT);
		trng->op = STARSIX_TRNG_IDLE;
		reinit_completion(&trng->random_done);
		reinit_completion(&trng->reseed_done);
		trng->cmd_err = -EIO;
		complete(&trng->random_done);
		complete(&trng->reseed_done);
		spin_unlock_irqrestore(&trng->write_lock, flags);
		return IRQ_HANDLED;
	}

	if (status & STARSIX_ISTAT_RAND_RDY) {
		writel(STARSIX_ISTAT_RAND_RDY, trng->base + STARSIX_ISTAT);
		/* Only a pending generation may publish a sample. */
		if (trng->op == STARSIX_TRNG_GENE_PENDING) {
			trng->op = STARSIX_TRNG_SAMPLE_READY;
			complete(&trng->random_done);
		}
	}

	if (status & STARSIX_ISTAT_SEED_DONE) {
		writel(STARSIX_ISTAT_SEED_DONE, trng->base + STARSIX_ISTAT);
		if (trng->op == STARSIX_TRNG_SEED_PENDING) {
			trng->op = STARSIX_TRNG_IDLE;
			complete(&trng->reseed_done);
		}
	}

	spin_unlock_irqrestore(&trng->write_lock, flags);
	return IRQ_HANDLED;
}

/*
 * hwrng cleanup: runs from core cleanup work after kref hits zero.
 * Clocks/PM still held by the init selection ref until pm_runtime_put.
 */
static void starsix_trng_cleanup(struct hwrng *rng)
{
	struct starsix_trng *trng = to_trng(rng);

	trng->rng_selected = false;
	starsix_trng_ie_mask(trng);
	/* Drain any ISR already in flight before clocks may gate. */
	synchronize_irq(trng->irq);

	/*
	 * Do not assert reset, write NOP, or disable clocks here: those
	 * are owned by probe remove. This put only drops the selection PM
	 * ref.
	 */
	pm_runtime_put(trng->dev);
}

/*
 * Consume one claimed sample. Caller must already have claimed ready
 * (one-generation-one-consume). Residual sticky RDY is already cleared
 * under the ownership lock in claim_ready. A fault observed after the
 * copy must not be returned as a successful fresh sample.
 */
static int starsix_trng_consume(struct starsix_trng *trng, void *buf,
				size_t chunk)
{
	int err;

	memcpy_fromio(buf, trng->base + STARSIX_RAND0, chunk);

	err = starsix_trng_cmd_err_get(trng);
	if (err)
		return err;

	return (int)chunk;
}

static int starsix_trng_read(struct hwrng *rng, void *buf, size_t max, bool wait)
{
	struct starsix_trng *trng = to_trng(rng);
	enum starsix_trng_op op;
	size_t chunk;
	int ret;

	if (!max)
		return 0;

	/* read only valid while selected (init held PM ref) */
	if (!trng->rng_selected)
		return -ENODEV;

	chunk = min_t(size_t, max, STARSIX_RAND_CHUNK);
	if (!chunk)
		return 0;

	/*
	 * wait=false must not sleep: report the fault and leave ordered
	 * recovery to a sleeping path (blocking read or fill thread).
	 */
	if (starsix_trng_cmd_err_get(trng)) {
		if (!wait)
			return -EIO;
		ret = starsix_trng_recover(trng);
		if (ret)
			return ret;
	}

	/* Claim any sample the ISR already published. */
	if (starsix_trng_claim_ready(trng))
		return starsix_trng_consume(trng, buf, chunk);

	if (!wait) {
		u32 stat;

		/*
		 * Nonblocking never sleeps: only the ISR turns pending into
		 * ready. If publication landed between the first claim and
		 * this snapshot, claim it; otherwise wait for the IRQ.
		 */
		op = starsix_trng_op_get(trng);
		if (starsix_trng_claim_ready(trng))
			return starsix_trng_consume(trng, buf, chunk);
		if (op != STARSIX_TRNG_IDLE)
			return 0;

		stat = readl(trng->base + STARSIX_STAT);
		if (stat & (STARSIX_STAT_RAND_GENERATING |
			    STARSIX_STAT_RAND_SEEDING))
			return 0;

		ret = starsix_trng_cmd(trng, STARSIX_CTRL_GENE_RANDNUM, false);
		/*
		 * -EAGAIN: generation started; wait for IRQ (return 0).
		 * -EBUSY: raced into a non-IDLE op; also wait for IRQ.
		 * Never issue a second CTRL or sleep from this path.
		 */
		if (ret == -EAGAIN || ret == -EBUSY)
			return 0;
		return ret;
	}

	/*
	 * Blocking: wait an existing pending generation, else start one.
	 * The ISR may publish SAMPLE_READY between claim and the op
	 * snapshot; reclaim instead of returning a spurious -EBUSY or
	 * issuing another CTRL while op is not IDLE.
	 */
	for (;;) {
		if (starsix_trng_claim_ready(trng))
			return starsix_trng_consume(trng, buf, chunk);

		op = starsix_trng_op_get(trng);

		if (op == STARSIX_TRNG_SAMPLE_READY) {
			if (starsix_trng_claim_ready(trng))
				return starsix_trng_consume(trng, buf, chunk);
			continue;
		}

		if (op == STARSIX_TRNG_GENE_PENDING) {
			unsigned long timeout;
			unsigned long flags;

			timeout = usecs_to_jiffies(STARSIX_CMD_TIMEOUT_US);
			if (!wait_for_completion_timeout(&trng->random_done,
							 timeout)) {
				spin_lock_irqsave(&trng->write_lock, flags);
				if (trng->op == STARSIX_TRNG_GENE_PENDING) {
					trng->op = STARSIX_TRNG_IDLE;
					if (!trng->cmd_err)
						trng->cmd_err = -EIO;
				}
				spin_unlock_irqrestore(&trng->write_lock,
						       flags);
				return -ETIMEDOUT;
			}

			if (starsix_trng_claim_ready(trng))
				return starsix_trng_consume(trng, buf, chunk);

			ret = starsix_trng_cmd_err_get(trng);
			return ret ? ret : -EIO;
		}

		if (op == STARSIX_TRNG_SEED_PENDING) {
			unsigned long timeout;

			timeout = usecs_to_jiffies(STARSIX_CMD_TIMEOUT_US);
			if (!wait_for_completion_timeout(&trng->reseed_done,
							 timeout))
				return -ETIMEDOUT;
			continue;
		}

		/* op is IDLE: start a new blocking generation */
		ret = starsix_trng_cmd(trng, STARSIX_CTRL_GENE_RANDNUM, true);
		if (ret == -EBUSY)
			continue;
		if (ret)
			return ret;

		if (starsix_trng_claim_ready(trng))
			return starsix_trng_consume(trng, buf, chunk);

		ret = starsix_trng_cmd_err_get(trng);
		return ret ? ret : -EIO;
	}
}

static int starsix_trng_probe(struct platform_device *pdev)
{
	struct starsix_trng *trng;
	int ret;
	int irq;

	trng = devm_kzalloc(&pdev->dev, sizeof(*trng), GFP_KERNEL);
	if (!trng)
		return -ENOMEM;

	platform_set_drvdata(pdev, trng);
	trng->dev = &pdev->dev;

	trng->base = devm_platform_ioremap_resource(pdev, 0);
	if (IS_ERR(trng->base))
		return dev_err_probe(&pdev->dev, PTR_ERR(trng->base),
				     "Error remapping memory for platform device.\n");

	irq = platform_get_irq(pdev, 0);
	if (irq < 0)
		return irq;
	trng->irq = irq;

	trng->hclk = devm_clk_get(&pdev->dev, "hclk");
	if (IS_ERR(trng->hclk))
		return dev_err_probe(&pdev->dev, PTR_ERR(trng->hclk),
				     "Error getting hardware reference clock\n");

	trng->ahb = devm_clk_get(&pdev->dev, "ahb");
	if (IS_ERR(trng->ahb))
		return dev_err_probe(&pdev->dev, PTR_ERR(trng->ahb),
				     "Error getting ahb reference clock\n");

	trng->rst = devm_reset_control_get_shared(&pdev->dev, NULL);
	if (IS_ERR(trng->rst))
		return dev_err_probe(&pdev->dev, PTR_ERR(trng->rst),
				     "Error getting hardware reset line\n");

	ret = starsix_trng_clk_enable(trng);
	if (ret)
		return dev_err_probe(&pdev->dev, ret,
				     "Failed to enable TRNG clocks\n");

	ret = reset_control_deassert(trng->rst);
	if (ret) {
		starsix_trng_clk_disable(trng);
		return dev_err_probe(&pdev->dev, ret,
				     "Failed to deassert TRNG reset\n");
	}

	init_completion(&trng->random_done);
	init_completion(&trng->reseed_done);
	spin_lock_init(&trng->write_lock);
	trng->op = STARSIX_TRNG_IDLE;

	/*
	 * Mask IE while clocks are valid and before the handler can run
	 * against unknown ISTAT. Explicit request_irq (not devm) so remove
	 * can free the IRQ before clocks gate.
	 */
	starsix_trng_ie_mask(trng);

	ret = request_irq(irq, starsix_trng_irq, 0, pdev->name, trng);
	if (ret) {
		reset_control_assert(trng->rst);
		starsix_trng_clk_disable(trng);
		return dev_err_probe(&pdev->dev, ret,
				     "Failed to register interrupt handler\n");
	}

	pm_runtime_set_active(&pdev->dev);
	pm_runtime_set_autosuspend_delay(&pdev->dev, 100);
	pm_runtime_use_autosuspend(&pdev->dev);
	pm_runtime_enable(&pdev->dev);

	trng->rng.name = dev_driver_string(&pdev->dev);
	trng->rng.init = starsix_trng_init;
	trng->rng.cleanup = starsix_trng_cleanup;
	trng->rng.read = starsix_trng_read;

	ret = devm_hwrng_register(&pdev->dev, &trng->rng);
	if (ret) {
		pm_runtime_disable(&pdev->dev);
		pm_runtime_set_suspended(&pdev->dev);
		/* Handler must not run against gated MMIO. */
		free_irq(irq, trng);
		reset_control_assert(trng->rst);
		starsix_trng_clk_disable(trng);
		return dev_err_probe(&pdev->dev, ret,
				     "Failed to register hwrng\n");
	}

	return 0;
}

static void starsix_trng_remove(struct platform_device *pdev)
{
	struct starsix_trng *trng = platform_get_drvdata(pdev);
	int ret;

	/*
	 * Explicitly unregister first. hwrng_unregister waits for core
	 * cleanup (selection put, IE mask, synchronize_irq) before return,
	 * so no read/fill thread can touch MMIO after clocks gate.
	 */
	devm_hwrng_unregister(&pdev->dev, &trng->rng);

	/*
	 * Hold a PM ref for final MMIO. On resume failure, skip IE/CTRL
	 * entirely; still free the IRQ and tear down PM/clocks/reset.
	 */
	ret = pm_runtime_resume_and_get(&pdev->dev);
	if (ret) {
		dev_warn(&pdev->dev, "runtime resume during remove: %d\n", ret);
		free_irq(trng->irq, trng);
		pm_runtime_disable(&pdev->dev);
		pm_runtime_set_suspended(&pdev->dev);
		starsix_trng_clk_disable(trng);
		reset_control_assert(trng->rst);
		return;
	}

	starsix_trng_ie_mask(trng);
	/* free_irq drains any in-flight handler before clocks may gate. */
	free_irq(trng->irq, trng);

	/* Drop the temporary get without scheduling autosuspend. */
	pm_runtime_put_noidle(&pdev->dev);

	pm_runtime_disable(&pdev->dev);
	pm_runtime_set_suspended(&pdev->dev);

	/* Disabled runtime PM will not call runtime_suspend; drop clocks here. */
	starsix_trng_clk_disable(trng);
	reset_control_assert(trng->rst);
}

static int starsix_trng_runtime_suspend(struct device *dev)
{
	struct starsix_trng *trng = dev_get_drvdata(dev);

	starsix_trng_clk_disable(trng);
	return 0;
}

static int starsix_trng_runtime_resume(struct device *dev)
{
	struct starsix_trng *trng = dev_get_drvdata(dev);

	return starsix_trng_clk_enable(trng);
}

static const struct dev_pm_ops starsix_trng_pm_ops = {
	SET_RUNTIME_PM_OPS(starsix_trng_runtime_suspend,
			   starsix_trng_runtime_resume, NULL)
};

static const struct of_device_id trng_dt_ids[] = {
	{ .compatible = "starsix,zm7110-trng" },
	{ }
};
MODULE_DEVICE_TABLE(of, trng_dt_ids);

static struct platform_driver starsix_trng_driver = {
	.probe	= starsix_trng_probe,
	.remove	= starsix_trng_remove,
	.driver	= {
		.name		= "zm7110-trng",
		.pm		= &starsix_trng_pm_ops,
		.of_match_table	= trng_dt_ids,
	},
};

module_platform_driver(starsix_trng_driver);

MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("Starsix True Random Number Generator");
