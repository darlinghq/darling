/* SPDX-License-Identifier: GPL-3.0-only */
/* The vdec channel kind for the provider core: register vdec_channel_ops (ids 1600-1799). */
#ifndef VDEC_CTL_H
#define VDEC_CTL_H

#include "dh_channel.h"
#include "vdec_engine.h"

/* Sessions a guest may hold: a CREATE beyond either number is DH_E_LIMIT with nothing made. The provider allows 8 connections to a process,
 * so one process can still take every place over several connections until the provider can tell a process's connections apart. */
#define VDEC_MAX_PER_CONN 4u
#define VDEC_MAX_TOTAL 16u

extern const dh_channel_ops vdec_channel_ops;
#ifdef DH_TEST_HOOKS
/* Makes the n-th allocation step of the next open() fail (1-based, 0 for none) and restarts the step count. */
void vdec_ctl_test_fail_step(int n);
int vdec_ctl_test_steps(void);
/* The engine config the last START used. */
vdec_engine_cfg vdec_ctl_test_last_cfg(void);
/* Makes close() fail to make its shutdown thread, so that it falls back to the dispatch pool. */
void vdec_ctl_test_fail_close_thread(int on);
#endif

#endif
