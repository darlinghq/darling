/* SPDX-License-Identifier: GPL-3.0-only */
/* Shared by vdec_engine.m (feed, session, teardown) and vdec_deliver.m (frames out). Not for users of the engine. */
#ifndef VDEC_ENGINE_PRIV_H
#define VDEC_ENGINE_PRIV_H

#include "vdec_engine.h"

#include <dispatch/dispatch.h>
#include <pthread.h>
#include <stdatomic.h>

/* node.flags carries the record's flags plus this internal one. */
#define VDEC_NODE_TERMINAL 0x80000000u

typedef struct {
	uint32_t kind, flags;
	uint64_t token;
	CMTime pts;
	CVPixelBufferRef pb;
	int32_t status, host_status;
} node;

typedef struct {
	uint64_t token;
	uint32_t flags;
	int used;
	uint64_t seq; /* submission order, so an abandoned drain reports its frames in decode order whatever slot they sit in */
} infl_entry;

/* What the VT callback holds. It outlives the engine when a slow drain is abandoned, so it owns q_lock and the closed flag: the
 * callback checks closed under the lock and then drops its frame. Freed by whichever of {close, the session's Invalidate} is last. */
typedef struct vdec_vt {
	atomic_int refs;
	pthread_mutex_t lock;
	int closed;
	struct vdec_engine *e;
	uint32_t cb_delay_us;
} vdec_vt;

struct vdec_engine {
	vdec_engine_cfg cfg;
	vdec_io io;
	uint32_t qcap;
	pthread_t feed, deliver;
	atomic_int stop;
	atomic_uint inflight, decode_calls, cb_calls, drain_timeouts, bad_release, published, fmt_accepted, fmt_recreated;
	int poisoned;
#ifdef DH_TEST_HOOKS
	int fail_recreate;
#endif
	vdec_vt *vt;
	node *q;
	uint32_t qhead, qcount;
	infl_entry *infl;
	uint64_t infl_seq; /* feed's, under q_lock */
	uint32_t *freel, nfree;
	dispatch_semaphore_t deliver_sem, credit_sem;
	atomic_int started, start_status, start_host;
	vdec_started_fn started_fn;
	void *started_ctx;
	CMVideoFormatDescriptionRef fd;
	VTDecompressionSessionRef sess;
	int dead;
	uint8_t *held;
	uint32_t *gen;
};

extern atomic_int vdec_g_threads;
void vdec_push(vdec_engine *e, const node *n);
int vdec_pop_node(vdec_engine *e, node *n);
void *vdec_deliver_main(void *arg);
void vdec_deliver_service(vdec_engine *e); /* the deliver thread's, and close()'s once that thread is gone */

#endif
