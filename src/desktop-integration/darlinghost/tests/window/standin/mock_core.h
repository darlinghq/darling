// SPDX-License-Identifier: GPL-3.0-only
// TEST STAND-IN for the provider core (dh_channel.c): enough of dh_channel.h to run a kind in one process, and to see what the kind asks
// of the core. dh_chan_handle and dh_chan_disconnect are the core's own in provider/dh_channel.c; these stand-ins only record the calls. Nothing under provider/ may use it.
#ifndef MOCK_CORE_H
#define MOCK_CORE_H
#include "dh_channel.h"

// What the kind asked of the core (all safe from any thread). violations: a rule of dh_channel.h broken by the kind (reserve outside a
// call or not rounded, closed before close() or twice, disconnect after closed).
int mc_closed(void), mc_violations(void), mc_disconnects(void);
uint64_t mc_reserved(void);      // bytes charged and not given back
void mc_set_cap(uint64_t bytes);  // 0: no cap on the bytes reserved
int32_t mc_reason(void); // the last disconnect reason

// A channel record with its handle already set (before open, as in audio's change). flags: DH_OFFSCREEN, DH_TEST.
dh_chan *mc_new(const dh_channel_ops *k, uint32_t conn, uint32_t flags, uint32_t mode);
// open(): on a failure the record is freed and the reserved bytes are given back, as the core does. ports: the request's rights.
int32_t mc_open(dh_chan *ch, const void *body, uint32_t n, const mach_port_t *ports, uint32_t np, dh_rsp *r);
int32_t mc_control(dh_chan *ch, int32_t id, const void *body, uint32_t n, dh_rsp *r);
void mc_close(dh_chan *ch);               // close(): the handle is invalid from now on
int mc_wait_closed(dh_chan *ch, int ms);  // waits for dh_chan_closed and frees the record; 0 if it came
#endif
