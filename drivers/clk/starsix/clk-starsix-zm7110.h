/* SPDX-License-Identifier: GPL-2.0 */
#ifndef __CLK_STARSIX_ZM7110_H
#define __CLK_STARSIX_ZM7110_H

#include "clk-starsix-zm71x0.h"

/* top clocks of ISP/VOUT domain from ZM7110 SYSCRG */
struct zm7110_top_sysclk {
	struct clk_bulk_data *top_clks;
	int top_clks_num;
};

int zm7110_reset_controller_register(struct zm71x0_clk_priv *priv,
				     const char *adev_name,
				     u32 adev_id);

#endif /* __CLK_STARSIX_ZM7110_H */
