/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Starsix Composable Cache Controller header file
 */

#ifndef __SOC_STARSIX_CCACHE_H
#define __SOC_STARSIX_CCACHE_H

struct notifier_block;

int register_starsix_ccache_error_notifier(struct notifier_block *nb);
int unregister_starsix_ccache_error_notifier(struct notifier_block *nb);

#define STARSIX_CCACHE_ERR_TYPE_CE 0
#define STARSIX_CCACHE_ERR_TYPE_UE 1

#endif /* __SOC_STARSIX_CCACHE_H */
