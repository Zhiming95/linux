/* SPDX-License-Identifier: GPL-2.0 */
#ifndef __SOC_STARSIX_RESET_ZM71X0_H
#define __SOC_STARSIX_RESET_ZM71X0_H

#include <linux/auxiliary_bus.h>
#include <linux/compiler_types.h>
#include <linux/container_of.h>

struct zm71x0_reset_adev {
	void __iomem *base;
	struct auxiliary_device adev;
};

#define to_zm71x0_reset_adev(_adev) \
	container_of((_adev), struct zm71x0_reset_adev, adev)

#endif
