/* SPDX-License-Identifier: GPL-3.0-only */
/* TEST ONLY. The dh_vdec_* client calls of darlinghost.h (plus dh_connect and dh_disconnect) in one process, over the V2 decode
 * engine and host VideoToolbox, so a backend written against those calls can be tested without the provider process. It
 * defines the same symbols as libdarlinghost: link one or the other. The dh_lb_* calls below are the fault injection. */
#ifndef DH_VDEC_LOOPBACK_H
#define DH_VDEC_LOOPBACK_H

#include "darlinghost.h"

/* In audio's newer header, not in this base. */
#ifndef DH_VFF_TERMINAL
#define DH_VFF_TERMINAL 0x4u
#endif

#ifdef __cplusplus
extern "C" {
#endif

/* Forget all injected faults and restart a gone provider. Live sessions that saw the provider go stay gone until destroyed. */
void dh_lb_reset(void);
/* The next n dh_vdec_create calls fail with status (DH_E_LIMIT for a full provider) and create nothing. */
void dh_lb_fail_create(int n, int32_t status);
/* At most max sessions live at once; one more create is DH_E_LIMIT and creates nothing. */
void dh_lb_limit_sessions(unsigned max);
/* The provider died: every call, and every call blocked in a wait, returns DH_E_PROVIDER_GONE from now on. */
void dh_lb_provider_gone(void);
/* The next descriptor carrying this token (a frame or a barrier) is consumed inside dh_vdec_next and never returned. */
void dh_lb_swallow_token(uint64_t token);
/* Breaks the session's bitstream framing, as a tampered ring would: the engine ends it with one DH_VFF_TERMINAL descriptor. */
int32_t dh_lb_poison(uint32_t conn, uint32_t s);
/* Sessions alive now, for leak checks. */
unsigned dh_lb_live_sessions(void);
/* Sessions allocated and freed since the start. Equal when no session is alive, no call is running and nothing leaked. */
void dh_lb_session_counts(unsigned *created, unsigned *freed);

#ifdef __cplusplus
}
#endif
#endif
