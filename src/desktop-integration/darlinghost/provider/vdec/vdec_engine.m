/* SPDX-License-Identifier: GPL-3.0-only */
/* Locking: q_lock (vdec_vt.lock) is a leaf (VT callback, feed's markers, deliver), never held across VT, memcpy or io calls. The
 * slot table is deliver's alone; stop and the counters are atomics. Credit: every node that reaches the deliver queue (frame,
 * barrier, both kinds of dropped) holds one credit from the moment feed takes it until the guest consumes its descriptor, so the
 * preallocated queue of qcap nodes cannot overflow and a stalled guest bounds the VT work in flight. */

#include "vdec_engine_priv.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

atomic_int vdec_g_threads;
#ifdef DH_TEST_HOOKS
static atomic_int g_background;
/* The n-th pthread_create of the next engine (1 deliver, 2 feed) fails; 0 for none. */
static atomic_int g_fail_spawn;
/* The test gate: from the hold_from-th callback on, vt_cb retains its frame and parks the real body on a group until release, so
 * VT never blocks and a drain times out at a moment the test chooses. Guarded by gate_lock; blocks hold their own references. */
static pthread_mutex_t gate_lock = PTHREAD_MUTEX_INITIALIZER;
static int gate_on;
static unsigned gate_from, gate_seen;
static dispatch_group_t gate_group;
static dispatch_semaphore_t gate_sem;
/* The start gate: a feed thread parks before it reports START, until release_start(). Also under gate_lock. */
static pthread_cond_t start_cv = PTHREAD_COND_INITIALIZER;
static int start_on;
static unsigned start_parked;
#endif

int vdec_engine_live_threads(void)
{
	return atomic_load(&vdec_g_threads);
}

#ifdef DH_TEST_HOOKS
int vdec_engine_wait_background(int secs)
{
	for (int i = 0; i < secs * 20 && atomic_load(&g_background); i++)
		usleep(50000);
	return atomic_load(&g_background) == 0;
}
#define BG(op) atomic_##op(&g_background, 1)

void vdec_engine_test_fail_spawn(int n)
{
	atomic_store(&g_fail_spawn, n);
}

void vdec_engine_test_hold(unsigned from)
{
	pthread_mutex_lock(&gate_lock);
	gate_on = 1;
	gate_from = from;
	gate_seen = 0;
	gate_group = dispatch_group_create();
	gate_sem = dispatch_semaphore_create(0);
	pthread_mutex_unlock(&gate_lock);
}

void vdec_engine_test_release(void)
{
	pthread_mutex_lock(&gate_lock);
	dispatch_semaphore_t sem = gate_sem;
	gate_on = 0;
	gate_group = nil;
	gate_sem = nil;
	pthread_mutex_unlock(&gate_lock);
	if (sem)
		dispatch_semaphore_signal(sem);
}

void vdec_engine_test_hold_start(void)
{
	pthread_mutex_lock(&gate_lock);
	start_on = 1;
	pthread_mutex_unlock(&gate_lock);
}

void vdec_engine_test_release_start(void)
{
	pthread_mutex_lock(&gate_lock);
	start_on = 0;
	pthread_cond_broadcast(&start_cv);
	pthread_mutex_unlock(&gate_lock);
}

unsigned vdec_engine_test_start_parked(void)
{
	pthread_mutex_lock(&gate_lock);
	unsigned n = start_parked;
	pthread_mutex_unlock(&gate_lock);
	return n;
}

static void start_gate(void)
{
	pthread_mutex_lock(&gate_lock);
	if (start_on) {
		struct timespec dl = { time(NULL) + 60, 0 }; /* a test that forgets to release does not hang */
		start_parked++;
		while (start_on && !pthread_cond_timedwait(&start_cv, &gate_lock, &dl))
			;
		start_parked--;
	}
	pthread_mutex_unlock(&gate_lock);
}
#else
#define BG(op) ((void)0)
#endif

static void fatal(const char *why)
{
	fprintf(stderr, "vdec_engine: %s\n", why);
	abort();
}

static void vt_release(vdec_vt *h)
{
	if (atomic_fetch_sub(&h->refs, 1) == 1) {
		pthread_mutex_destroy(&h->lock);
		free(h);
	}
}

static void push_locked(vdec_engine *e, const node *n)
{
	if (e->qcount == e->qcap)
		fatal("deliver queue overflow: a node was pushed without a credit");
	e->q[(e->qhead + e->qcount++) % e->qcap] = *n;
	dispatch_semaphore_signal(e->deliver_sem);
}

void vdec_push(vdec_engine *e, const node *n)
{
	pthread_mutex_lock(&e->vt->lock);
	push_locked(e, n);
	pthread_mutex_unlock(&e->vt->lock);
}

int vdec_pop_node(vdec_engine *e, node *n)
{
	pthread_mutex_lock(&e->vt->lock);
	int ok = e->qcount > 0;
	if (ok) {
		*n = e->q[e->qhead];
		e->qhead = (e->qhead + 1) % e->qcap;
		e->qcount--;
	}
	pthread_mutex_unlock(&e->vt->lock);
	return ok;
}

static void take_credit(vdec_engine *e)
{
	atomic_fetch_add(&e->inflight, 1);
}

static void vt_cb_body(vdec_vt *h, void *refcon, OSStatus st, VTDecodeInfoFlags info, CVImageBufferRef pb, CMTime pts)
{
	pthread_mutex_lock(&h->lock);
	if (h->closed) { /* the engine is gone: an abandoned drain finished late */
		pthread_mutex_unlock(&h->lock);
		return;
	}
	vdec_engine *e = h->e;
	uint32_t idx = (uint32_t)(uintptr_t)refcon - 1;
	if (idx >= e->qcap || !e->infl[idx].used)
		fatal("a second callback for one frame");
	infl_entry in = e->infl[idx];
	e->infl[idx].used = 0;
	e->freel[e->nfree++] = idx;
	atomic_fetch_add(&e->cb_calls, 1);
	node n = { VDEC_FRAME_FRAME, in.flags, in.token, pts, NULL, 0, st };
	if (st || !pb || (info & kVTDecodeInfo_FrameDropped)) {
		n.kind = VDEC_FRAME_DROPPED;
		n.status = VDEC_E_PROVIDER;
	} else {
		n.pb = (CVPixelBufferRef)CFRetain(pb);
	}
	push_locked(e, &n);
	pthread_mutex_unlock(&h->lock);
}

static void vt_cb(void *ctx, void *refcon, OSStatus st, VTDecodeInfoFlags info, CVImageBufferRef pb, CMTime pts, CMTime dur)
{
	(void)dur;
	vdec_vt *h = ctx;
#ifdef DH_TEST_HOOKS
	if (h->cb_delay_us)
		usleep(h->cb_delay_us);
	pthread_mutex_lock(&gate_lock);
	int park = gate_on && gate_seen++ >= gate_from;
	dispatch_group_t grp = gate_group;
	dispatch_semaphore_t sem = gate_sem;
	pthread_mutex_unlock(&gate_lock);
	if (park) {
		if (pb)
			CFRetain(pb);
		dispatch_group_async(grp, dispatch_get_global_queue(QOS_CLASS_UTILITY, 0), ^{
			dispatch_semaphore_wait(sem, DISPATCH_TIME_FOREVER);
			dispatch_semaphore_signal(sem); /* the next parked body */
			vt_cb_body(h, refcon, st, info, pb, pts);
			if (pb)
				CFRelease(pb);
		});
		return;
	}
#endif
	vt_cb_body(h, refcon, st, info, pb, pts);
}

/* A drain that timed out: from here every late callback returns on closed without touching the table, so each frame still in
 * flight is answered here instead, once, with the credit it already holds. Decode order, not table order. */
static void abandon_inflight(vdec_engine *e)
{
	uint32_t order[e->qcap], n = 0;
	pthread_mutex_lock(&e->vt->lock);
	e->vt->closed = 1;
	for (uint32_t i = 0; i < e->qcap; i++) {
		if (!e->infl[i].used)
			continue;
		uint32_t j = n++;
		for (; j > 0 && e->infl[order[j - 1]].seq > e->infl[i].seq; j--)
			order[j] = order[j - 1];
		order[j] = i;
	}
	for (uint32_t k = 0; k < n; k++) {
		infl_entry *in = &e->infl[order[k]];
		node d = { VDEC_FRAME_DROPPED, in->flags, in->token, kCMTimeInvalid, NULL, VDEC_E_PROVIDER, 0 };
		in->used = 0;
		e->freel[e->nfree++] = order[k];
		push_locked(e, &d);
	}
	pthread_mutex_unlock(&e->vt->lock);
}

typedef struct {
	atomic_int state; /* 0 running, 1 done, 2 abandoned by the waiter */
	atomic_int refs;  /* the waiter and the block: the last one frees */
	dispatch_semaphore_t done;
} drain_st;

static void drain_unref(drain_st *d)
{
	if (atomic_fetch_sub(&d->refs, 1) == 1) {
		d->done = nil;
		free(d);
	}
}

/* Finish, then Wait. On this host VT holds no frames back, so every frame gets its callback without Finish, with or without
 * temporal processing: Finish's effect cannot be tested here, and it stays for hosts that do hold frames. Bounded, because a hung
 * VT must not hang close(). Past the bound the session goes to the drain block, which invalidates and releases it (and the
 * callback's session reference) whenever the slow callbacks let it; the engine only stops decoding. The block holds its own
 * reference to the semaphore and touches d only before it drops its share, so neither side can free what the other still uses. */
static void drain(vdec_engine *e)
{
	drain_st *d = calloc(1, sizeof(*d));
	atomic_init(&d->refs, 2);
	d->done = dispatch_semaphore_create(0);
	dispatch_semaphore_t done = d->done;
	vdec_vt *vt = e->vt;
	VTDecompressionSessionRef s = (VTDecompressionSessionRef)CFRetain(e->sess);
#ifdef DH_TEST_HOOKS
	pthread_mutex_lock(&gate_lock);
	dispatch_group_t gate = gate_group;
	pthread_mutex_unlock(&gate_lock);
#endif
	BG(fetch_add);
	dispatch_async(dispatch_get_global_queue(QOS_CLASS_UTILITY, 0), ^{
		VTDecompressionSessionFinishDelayedFrames(s);
		VTDecompressionSessionWaitForAsynchronousFrames(s);
#ifdef DH_TEST_HOOKS
		if (gate) /* parked callback bodies still use vt */
			dispatch_group_wait(gate, DISPATCH_TIME_FOREVER);
#endif
		int prev = atomic_exchange(&d->state, 1);
		if (prev == 2) {
			VTDecompressionSessionInvalidate(s);
			CFRelease(s); /* the engine's reference, handed over */
			vt_release(vt);
		} else {
			dispatch_semaphore_signal(done);
		}
		drain_unref(d);
		CFRelease(s);
		BG(fetch_sub);
	});
	if (dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 2 * NSEC_PER_SEC)) &&
	    atomic_exchange(&d->state, 2) != 1) {
		atomic_fetch_add(&e->drain_timeouts, 1);
		fprintf(stderr, "vdec_engine: VT drain timed out, leaving the session to the drain block\n");
		e->sess = NULL;
		e->dead = 1;
		abandon_inflight(e);
	}
	drain_unref(d);
}

static void marker(vdec_engine *e, uint32_t kind, uint64_t token, int32_t status, int32_t host)
{
	take_credit(e);
	node n = { kind, 0, token, kCMTimeInvalid, NULL, status, host };
	vdec_push(e, &n);
}

static int same_ext(CFTypeRef a, CFTypeRef b)
{
	return a == b || (a && b && CFEqual(a, b));
}

/* VT accepts a description that only changes the colour tags but then, for 420v output, keeps stamping frames with the old ones
 * (420f and BGRA were seen to follow the new tags), so a change in them starts a new session whatever the format. */
static int same_colour(CMVideoFormatDescriptionRef x, CMVideoFormatDescriptionRef y)
{
	CFStringRef keys[] = { kCMFormatDescriptionExtension_ColorPrimaries, kCMFormatDescriptionExtension_TransferFunction,
		kCMFormatDescriptionExtension_YCbCrMatrix, kCMFormatDescriptionExtension_FullRangeVideo };
	for (int i = 0; i < 4; i++)
		if (!same_ext(CMFormatDescriptionGetExtension(x, keys[i]), CMFormatDescriptionGetExtension(y, keys[i])))
			return 0;
	return 1;
}

/* A new avcC mid-stream. VT keeps its session when it can take the new description; otherwise the frames before it are drained
 * out, the session is replaced, and frames of a new size above slot_bytes are dropped by deliver. */
static void format_change(vdec_engine *e, const vdec_rec *r)
{
	CMVideoFormatDescriptionRef nfd = NULL;
	OSStatus st = vdec_fmt_create_desc(r->data, r->len, &nfd);
	if (st)
		return marker(e, VDEC_FRAME_DROPPED, r->token, st == paramErr ? VDEC_E_INVAL : VDEC_E_PROVIDER, st);
	if (e->dead) {
		CFRelease(nfd);
		return marker(e, VDEC_FRAME_DROPPED, r->token, VDEC_E_PROVIDER, 0);
	}
	if (VTDecompressionSessionCanAcceptFormatDescription(e->sess, nfd) && same_colour(e->fd, nfd)) {
		atomic_fetch_add(&e->fmt_accepted, 1);
	} else {
		drain(e);
		if (e->dead) { /* the drain timed out and the session now belongs to its block */
			CFRelease(nfd);
			return marker(e, VDEC_FRAME_DROPPED, r->token, VDEC_E_PROVIDER, 0);
		}
		VTDecompressionSessionInvalidate(e->sess);
		CFRelease(e->sess);
		e->sess = NULL;
		/* The new session inherits the old one's reference to the callback context. */
#ifdef DH_TEST_HOOKS
		st = e->fail_recreate ? kVTVideoDecoderUnsupportedDataFormatErr : 0;
		if (!st)
#endif
			st = vdec_fmt_session_create(nfd, e->cfg.fmt, e->cfg.low_latency, vt_cb, e->vt, &e->sess);
		if (st) {
			CFRelease(nfd);
			vt_release(e->vt);
			e->dead = 1;
			return marker(e, VDEC_FRAME_DROPPED, r->token, VDEC_E_PROVIDER, st);
		}
		atomic_fetch_add(&e->fmt_recreated, 1);
	}
	CFRelease(e->fd);
	e->fd = nfd;
}

static void feed_record(vdec_engine *e, const vdec_rec *r)
{
	uint32_t f = r->flags, act = f & (VDEC_REC_FORMAT | VDEC_REC_BARRIER | VDEC_REC_END);
	/* One record, one action: FORMAT, BARRIER and END stand alone, and the last two carry no payload. */
	if ((f & ~(VDEC_REC_KEYFRAME | VDEC_REC_DISCONTINUITY | act)) || (act & (act - 1)) || (act && f != act) ||
	    (act & (VDEC_REC_BARRIER | VDEC_REC_END) && r->len))
		return marker(e, VDEC_FRAME_DROPPED, r->token, VDEC_E_INVAL, 0);
	if (f & VDEC_REC_FORMAT)
		return format_change(e, r);
	if (act) { /* BARRIER, and END as the end of the stream: both leave the session usable */
		take_credit(e);
		if (!e->dead)
			drain(e);
		node n = { VDEC_FRAME_BARRIER, 0, r->token, kCMTimeInvalid, NULL, 0, 0 };
		return vdec_push(e, &n);
	}
	if (f & VDEC_REC_DISCONTINUITY && !e->dead)
		drain(e);
	if (e->dead || !r->len)
		return marker(e, VDEC_FRAME_DROPPED, r->token, e->dead ? VDEC_E_PROVIDER : VDEC_E_INVAL, 0);
	take_credit(e);
	pthread_mutex_lock(&e->vt->lock);
	uint32_t idx = e->freel[--e->nfree];
	e->infl[idx] = (infl_entry){ r->token, f, 1, ++e->infl_seq };
	pthread_mutex_unlock(&e->vt->lock);
	vdec_sample s = { r->pts, r->dts, (f & VDEC_REC_KEYFRAME) != 0, r->data, r->len, (f & VDEC_REC_DISCONTINUITY) != 0 };
	CMSampleBufferRef sb = NULL;
	OSStatus st = vdec_fmt_make_sample(&s, e->fd, &sb);
	if (!st) {
		VTDecodeInfoFlags inf;
		atomic_fetch_add(&e->decode_calls, 1);
		st = VTDecompressionSessionDecodeFrame(e->sess, sb, kVTDecodeFrame_EnableAsynchronousDecompression,
		    (void *)(uintptr_t)(idx + 1), &inf);
		CFRelease(sb);
		if (st)
			atomic_fetch_sub(&e->decode_calls, 1);
	}
	if (st) { /* no callback will come for this one */
		pthread_mutex_lock(&e->vt->lock);
		e->infl[idx].used = 0;
		e->freel[e->nfree++] = idx;
		pthread_mutex_unlock(&e->vt->lock);
		node n = { VDEC_FRAME_DROPPED, f, r->token, r->pts, NULL, VDEC_E_PROVIDER, st };
		vdec_push(e, &n);
	}
}

static void report_start(vdec_engine *e, int32_t st, int32_t host)
{
	atomic_store(&e->start_status, st);
	atomic_store(&e->start_host, host);
	atomic_store(&e->started, 1);
	if (e->started_fn)
		e->started_fn(e->started_ctx, st, host);
}

static void *feed_main(void *arg)
{
	vdec_engine *e = arg;
	vdec_rec r;
	int32_t st = VDEC_E_INVAL, host = 0;
	/* Record 0 is already in the ring when START arrives, so this never waits. -1 (poisoned) is truthy and leaves r unset, so only
	 * 1 starts a session. */
	if (e->io.pop(e->io.ctx, &r, 0) == 1 && (r.flags & VDEC_REC_FORMAT)) {
		host = vdec_fmt_create_desc(r.data, r.len, &e->fd);
		if (host == noErr) {
			st = 0;
			host = vdec_fmt_session_create(e->fd, e->cfg.fmt, e->cfg.low_latency, vt_cb, e->vt, &e->sess);
			if (host)
				st = VDEC_E_PROVIDER;
		} else if (host != paramErr) {
			st = VDEC_E_PROVIDER;
		}
	}
	if (st) /* no session will ever hold the callback context */
		vt_release(e->vt);
#ifdef DH_TEST_HOOKS
	start_gate(); /* keeps a START pending for as long as a test needs */
#endif
	report_start(e, st, host);
	while (!st && !atomic_load(&e->stop)) {
		if (e->poisoned || atomic_load(&e->inflight) >= e->qcap) {
			dispatch_semaphore_wait(e->credit_sem, dispatch_time(DISPATCH_TIME_NOW, 100 * NSEC_PER_MSEC));
			continue;
		}
		int got = e->io.pop(e->io.ctx, &r, 100);
		if (got < 0) { /* one terminal descriptor, after every frame already in flight, then the ring is left alone */
			e->poisoned = 1;
			if (!e->dead && e->sess)
				drain(e);
			take_credit(e);
			node t = { VDEC_FRAME_DROPPED, VDEC_NODE_TERMINAL, 0, kCMTimeInvalid, NULL, VDEC_E_INVAL, 0 };
			vdec_push(e, &t);
		} else if (got) {
			feed_record(e, &r);
		}
	}
	if (e->sess) {
		if (!e->dead)
			drain(e);
		if (e->sess) { /* not handed to a drain block */
			VTDecompressionSessionInvalidate(e->sess);
			CFRelease(e->sess);
			vt_release(e->vt);
		}
	}
	if (e->fd)
		CFRelease(e->fd);
	atomic_fetch_sub(&vdec_g_threads, 1);
	return NULL;
}

void vdec_engine_poke(vdec_engine *e)
{
	dispatch_semaphore_signal(e->deliver_sem);
}

int vdec_engine_started(vdec_engine *e, int32_t *status, int32_t *host_status)
{
	if (!atomic_load(&e->started))
		return 0;
	*status = atomic_load(&e->start_status);
	*host_status = atomic_load(&e->start_host);
	return 1;
}

void vdec_engine_stats_get(vdec_engine *e, vdec_engine_stats *s)
{
	*s = (vdec_engine_stats){ atomic_load(&e->inflight), atomic_load(&e->decode_calls), atomic_load(&e->cb_calls),
		atomic_load(&e->drain_timeouts), atomic_load(&e->bad_release), atomic_load(&e->published), atomic_load(&e->fmt_accepted),
		atomic_load(&e->fmt_recreated) };
}

static void destroy(vdec_engine *e)
{
	node n;
	while (vdec_pop_node(e, &n))
		if (n.pb)
			CFRelease(n.pb);
	free(e->q);
	free(e->infl);
	free(e->freel);
	free(e->held);
	free(e->gen);
	/* calloc'd memory is not torn down by ARC, so the semaphores are let go by hand. */
	e->deliver_sem = nil;
	e->credit_sem = nil;
	free(e);
}

void vdec_engine_close_stats(vdec_engine *e, vdec_engine_stats *out)
{
	atomic_store(&e->stop, 1);
	e->io.wake(e->io.ctx);
	dispatch_semaphore_signal(e->credit_sem);
	dispatch_semaphore_signal(e->deliver_sem);
	pthread_join(e->feed, NULL);
	pthread_join(e->deliver, NULL);
	vdec_deliver_service(e); /* the thread can see stop and leave before the wake-up: read what came in between */
	/* After a completed drain every decode call has had its callback; a mismatch means the drain was skipped. */
	if (!atomic_load(&e->drain_timeouts) && atomic_load(&e->cb_calls) != atomic_load(&e->decode_calls))
		fatal("close with callbacks outstanding");
	if (out)
		vdec_engine_stats_get(e, out); /* both threads are gone: nothing counts after this */
	vdec_vt *h = e->vt;
	pthread_mutex_lock(&h->lock);
	h->closed = 1;
	h->e = NULL;
	pthread_mutex_unlock(&h->lock);
	destroy(e);
	vt_release(h);
}

void vdec_engine_close(vdec_engine *e)
{
	vdec_engine_close_stats(e, NULL);
}

static int spawn(pthread_t *t, void *(*fn)(void *), void *arg)
{
#ifdef DH_TEST_HOOKS
	if (atomic_fetch_sub(&g_fail_spawn, 1) == 1)
		return -1;
#endif
	return pthread_create(t, NULL, fn, arg);
}

OSStatus vdec_engine_create(const vdec_engine_cfg *cfg, const vdec_io *io, vdec_started_fn started, void *ctx,
    vdec_engine **out)
{
	if (cfg->slots < 2 || cfg->slots > 16 || !cfg->slot_bytes)
		return paramErr;
	vdec_engine *e = calloc(1, sizeof(*e));
	e->cfg = *cfg;
	e->io = *io;
	e->started_fn = started;
	e->started_ctx = ctx;
	e->qcap = cfg->slots + 4;
	e->vt = calloc(1, sizeof(*e->vt));
	atomic_init(&e->vt->refs, 2); /* the engine's, and the session's until it is invalidated */
	pthread_mutex_init(&e->vt->lock, NULL);
	e->vt->e = e;
	e->q = calloc(e->qcap, sizeof(node));
	e->infl = calloc(e->qcap, sizeof(infl_entry));
	e->freel = calloc(e->qcap, sizeof(uint32_t));
	for (uint32_t i = 0; i < e->qcap; i++)
		e->freel[e->nfree++] = i;
	e->held = calloc(cfg->slots, 1);
	e->gen = calloc(cfg->slots, sizeof(uint32_t));
	e->deliver_sem = dispatch_semaphore_create(0);
	e->credit_sem = dispatch_semaphore_create(0);
#ifdef DH_TEST_HOOKS
	/* Lets a test hold every VT callback back, so a barrier that skips Wait is caught almost surely and a slow drain is reproducible. */
	e->fail_recreate = getenv("DH_VDEC_TEST_FAIL_RECREATE") != NULL; /* makes the next session replacement fail */
	if (getenv("DH_VDEC_TEST_CB_DELAY_US"))
		e->vt->cb_delay_us = (uint32_t)atoi(getenv("DH_VDEC_TEST_CB_DELAY_US"));
#endif
	/* Deliver first: feed runs the start hook at once, so no hook may run unless both threads exist. */
	atomic_fetch_add(&vdec_g_threads, 1);
	if (spawn(&e->deliver, vdec_deliver_main, e)) {
		atomic_fetch_sub(&vdec_g_threads, 1);
		vdec_vt *h = e->vt;
		destroy(e);
		vt_release(h);
		vt_release(h); /* no session will hold its reference */
		return VDEC_E_PROVIDER;
	}
	atomic_fetch_add(&vdec_g_threads, 1);
	if (spawn(&e->feed, feed_main, e)) {
		atomic_fetch_sub(&vdec_g_threads, 1);
		atomic_store(&e->stop, 1);
		dispatch_semaphore_signal(e->deliver_sem);
		pthread_join(e->deliver, NULL);
		vdec_vt *h = e->vt;
		destroy(e);
		vt_release(h);
		vt_release(h);
		return VDEC_E_PROVIDER;
	}
	*out = e;
	return noErr;
}
