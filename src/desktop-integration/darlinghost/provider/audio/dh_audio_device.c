// SPDX-License-Identifier: GPL-3.0-only
// placeholder until the device sink lands
#include "dh_audio_engine_int.h"
int32_t dh_aeng_dev_probe(uint32_t *rate, uint32_t *period, uint32_t *latency) { (void)rate; (void)period; (void)latency; return DH_E_UNSUPPORTED; }
int32_t dh_aeng_dev_open(dh_aeng *e) { (void)e; return DH_E_UNSUPPORTED; }
void dh_aeng_dev_stop(dh_aeng *e) { (void)e; }
int dh_aeng_have_device(void) { return 0; }
