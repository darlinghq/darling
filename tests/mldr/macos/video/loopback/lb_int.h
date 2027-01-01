/* SPDX-License-Identifier: GPL-3.0-only */
/* Shared by the loopback's files. Not for its users. One global mutex guards every session, and each session waits on its own
 * condition, so the rules of the real client (one submitter and one consumer per session, any thread) hold trivially and destroy
 * can wake every waiter. */
#ifndef LB_INT_H
#define LB_INT_H

#include "dh_vdec_loopback.h"
#include "vdec_engine.h"

#include <errno.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define REC_HDR 44u
#define MAX_EXTRA 65536u
#define CONN 0x10c0u
/* The wire rounds shared sizes to 16 KiB on every host, whatever its page size. */
#define LB_ROUND (4u * 4096u)

typedef struct rec {
	struct rec *next;
	int poison; /* the engine's pop reports a broken ring here; no flags value of a caller can mean that */
	uint32_t flags, len;
	uint64_t token;
	CMTime pts, dts;
	uint8_t data[];
} rec;

typedef struct session {
	struct session *next;
	uint32_t handle, conn, slots, slot_bytes, ring_bytes, dcap;
	int refs; /* one of create, dropped by the destroy that sets dead, and one of each running call */
	int dead, gone, started, poisoned, woke;
	int32_t start_status;
	pthread_cond_t cv;
	rec *head, *tail, *cur;
	uint64_t used; /* bitstream bytes queued */
	vdec_desc *ring;
	uint32_t dhead, dcount, tail_adv, nrel;
	uint32_t rel[64][2];
	uint8_t *mem;
	uint32_t held[16]; /* generation + 1, 0 when the slot is not with the guest */
	vdec_desc hdesc[16];
	vdec_engine *eng; /* lb_G once the session is listed; destroy takes it out before it frees it */
} session;

typedef struct {
	int forever;
	struct timespec until;
} deadline;

extern pthread_mutex_t lb_G;
extern session *lb_sessions;
extern uint32_t lb_next_handle;
extern unsigned lb_live, lb_max_live, lb_creating, lb_created, lb_freed;
extern int lb_gone, lb_conn_open, lb_fail_n, lb_have_swallow;
extern int32_t lb_fail_status;
extern uint64_t lb_swallow;

void lb_copy(void *d, const void *s, size_t n);
void lb_dl_init(deadline *d, uint32_t us);
/* G held. 1 when the deadline passed. */
int lb_dl_wait(session *s, deadline *d);
void lb_session_free(session *s);
void lb_unref(session *s);
/* Wakes the engine's deliver thread unless destroy took the engine already. lb_G not held: this takes it. */
void lb_poke(session *s);
/* The error a call on s returns now, G held; 0 when it may go on. */
int32_t lb_state(session *s);
int32_t lb_acquire(uint32_t conn, uint32_t h, session **out);
/* s carries one reference the caller took; this takes it over, and drops the one of create when s was not dead yet. */
void lb_destroy(session *s);
int io_pop(void *ctx, vdec_rec *r, int ms);
void io_wake(void *ctx);
int io_publish(void *ctx, const vdec_desc *d);
uint32_t io_tail(void *ctx);
int io_pop_release(void *ctx, uint32_t *slot, uint32_t *gen);
uint8_t *io_slot(void *ctx, uint32_t slot);
void on_started(void *ctx, int32_t st, int32_t host);

#endif
