// SPDX-License-Identifier: GPL-3.0-only
// TEST STAND-IN for the provider core: see mock_core.h.
#include "dh_region.h"
#include "mock_core.h"
#include <dispatch/dispatch.h>
#include <pthread.h>
#include <mach/mach.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>

struct dh_chan {
	const dh_channel_ops *k; uint32_t handle, conn, flags, mode;
	void *state; uint64_t bytes;
	atomic_int in_call, close_called, closed;
	dispatch_semaphore_t done;
};
static atomic_uint next_handle = 1;
static atomic_int n_disc, n_closed, n_viol;
static _Atomic uint64_t reserved;
static pthread_mutex_t rmu = PTHREAD_MUTEX_INITIALIZER; static int32_t reason;
int mc_closed(void) { return atomic_load(&n_closed); }
int mc_violations(void) { return atomic_load(&n_viol); }
int mc_disconnects(void) { return atomic_load(&n_disc); }
uint64_t mc_reserved(void) { return atomic_load(&reserved); }
int32_t mc_reason(void) { pthread_mutex_lock(&rmu); int32_t r = reason; pthread_mutex_unlock(&rmu); return r; }

dh_chan *mc_new(const dh_channel_ops *k, uint32_t conn, uint32_t flags, uint32_t mode)
{
	dh_chan *ch = calloc(1, sizeof *ch);
	ch->k = k; ch->conn = conn; ch->flags = flags; ch->mode = mode; ch->handle = atomic_fetch_add(&next_handle, 1);
	ch->done = dispatch_semaphore_create(0);
	return ch;
}

static void free_ch(dh_chan *ch) { dispatch_release(ch->done); free(ch); }

int32_t mc_open(dh_chan *ch, const void *body, uint32_t n, const mach_port_t *ports, uint32_t np, dh_rsp *r)
{
	dh_req q = { ch->k->open_id, ch->conn, ch->flags, ch->mode, body, n, np, ports };
	*r = (dh_rsp){ 0 };
	atomic_store(&ch->in_call, 1);
	int32_t st = ch->k->open(ch, &q, r, &ch->state);
	atomic_store(&ch->in_call, 0);
	if (st) { // as the core: the bytes come back, and the request's rights are released
		atomic_fetch_sub(&reserved, ch->bytes); free_ch(ch); *r = (dh_rsp){ 0 };
		for (uint32_t i = 0; i < np; i++) mach_port_deallocate(mach_task_self(), ports[i]);
	}
	r->body[0] = (uint32_t)st; r->body[1] = st ? 0 : ch->handle;
	return st;
}

int32_t mc_control(dh_chan *ch, int32_t id, const void *body, uint32_t n, dh_rsp *r)
{
	dh_req q = { id, ch->conn, ch->flags, ch->mode, body, n, 0, NULL };
	*r = (dh_rsp){ 0 };
	atomic_store(&ch->in_call, 1);
	int32_t st = ch->k->control(ch, ch->state, &q, r);
	atomic_store(&ch->in_call, 0);
	r->body[0] = (uint32_t)st;
	return st;
}

void mc_close(dh_chan *ch) { atomic_store(&ch->close_called, 1); ch->k->close(ch, ch->state); }

int mc_wait_closed(dh_chan *ch, int ms)
{
	if (dispatch_semaphore_wait(ch->done, dispatch_time(DISPATCH_TIME_NOW, (int64_t)ms * NSEC_PER_MSEC))) return -1;
	atomic_fetch_sub(&reserved, ch->bytes); free_ch(ch);
	return 0;
}

static _Atomic uint64_t cap; // 0: none
void mc_set_cap(uint64_t bytes) { atomic_store(&cap, bytes); }
int32_t dh_chan_reserve(dh_chan *ch, uint64_t bytes)
{
	if (!atomic_load(&ch->in_call)) { atomic_fetch_add(&n_viol, 1); return DH_E_INVAL; }
	if (bytes % DH_REGION_UNIT) { atomic_fetch_add(&n_viol, 1); } // the kind must pass a rounded size
	if (atomic_load(&cap) && atomic_load(&reserved) + bytes > atomic_load(&cap)) return DH_E_LIMIT;
	ch->bytes += bytes; atomic_fetch_add(&reserved, bytes);
	return DH_OK;
}
uint32_t dh_chan_handle(const dh_chan *ch) { return ch->handle; }
void dh_chan_closed(dh_chan *ch)
{
	if (!atomic_load(&ch->close_called) || atomic_exchange(&ch->closed, 1)) { atomic_fetch_add(&n_viol, 1); return; }
	atomic_fetch_add(&n_closed, 1);
	dispatch_semaphore_t d = ch->done; dispatch_retain(d); // the waiter frees the record as soon as it wakes
	dispatch_semaphore_signal(d); dispatch_release(d);
}
void dh_chan_disconnect(dh_chan *ch, int32_t why)
{
	if (atomic_load(&ch->closed)) { atomic_fetch_add(&n_viol, 1); } // after dh_chan_closed the record may be anybody's
	pthread_mutex_lock(&rmu); reason = why; pthread_mutex_unlock(&rmu);
	atomic_fetch_add(&n_disc, 1);
}
