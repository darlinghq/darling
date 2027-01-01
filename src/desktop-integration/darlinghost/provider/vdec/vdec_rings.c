/* SPDX-License-Identifier: GPL-3.0-only */
/* The engine's transport over the shared rings (vdec_io): the bitstream byte ring in, the descriptor ring and the release ring out,
 * and the four doorbells. The peer is hostile: every value from shared memory is copied once, checked as a copy, and the ring
 * objects (dh_ring.h) refuse index words that break their rules. A ring that breaks them, or a record that does, poisons the session:
 * pop then returns -1 for ever, and the engine ends the stream with one terminal descriptor.
 *
 * Threads. pop and has_record0: the feed thread (has_record0 before it exists). publish, tail_advanced, pop_release: the deliver
 * thread. wake: any thread. The bell thread only waits on the release doorbell. Bells are rung after EVERY publish and EVERY release,
 * with no "only if it was empty" shortcut (dh_ring.h says why). */

#include "vdec_rings.h"
#include "vdec_proto.h"


#include "dh_ring.h"

#include <pthread.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>

#define EXTRA 40u /* a dh_vdec_record after its length */
#define SLICE_MS 100
#define GRAN (16u << 10)
#define LINE 128u

DH_STATIC_ASSERT(sizeof(dh_vdec_record) == 4 + EXTRA, vdec_rec_extra);
DH_STATIC_ASSERT(sizeof(dh_vdec_frame) <= LINE, vdec_frame_record);
DH_STATIC_ASSERT(VDEC_REC_KEYFRAME == DH_VREC_KEYFRAME && VDEC_REC_DISCONTINUITY == DH_VREC_DISCONTINUITY && VDEC_REC_END == DH_VREC_END &&
    VDEC_REC_BARRIER == DH_VREC_BARRIER && VDEC_REC_FORMAT == DH_VREC_FORMAT, vdec_rec_flags);
DH_STATIC_ASSERT(VDEC_FRAME_FRAME == DH_VFRAME_FRAME && VDEC_FRAME_DROPPED == DH_VFRAME_DROPPED && VDEC_FRAME_BARRIER == DH_VFRAME_BARRIER,
    vdec_frame_kinds);
DH_STATIC_ASSERT(VDEC_E_INVAL == DH_E_INVAL && VDEC_E_PROVIDER == DH_E_PROVIDER && VDEC_E_UNSUPPORTED == DH_E_UNSUPPORTED, vdec_status);

enum { BAD_BS = 1, BAD_DESC = 2, BAD_REL = 4 };
static atomic_int g_bell_threads;

struct vdec_rings {
	vdec_rings_cfg cfg;
	dh_ring bs, desc, rel;
	uint8_t *buf; /* a private copy of the payload: the guest cannot change it while the engine reads it */
	uint32_t buf_bytes, prev_tail;
	atomic_int stop, bell_stop;
	atomic_int bad; /* bits of the rings the guest broke: BAD_BS, BAD_DESC, BAD_REL. Each ring stops on its own: a broken bitstream still gets its terminal descriptor */
	atomic_uint expired;
	vdec_engine *engine;
	pthread_t bell;
	int bell_up;
};

static uint64_t align_up(uint64_t v, uint64_t a) { return (v + a - 1) / a * a; }

static uint32_t pow2_from(uint32_t n)
{
	uint32_t p = 1;
	while (p < n)
		p <<= 1;
	return p;
}

int32_t vdec_rings_layout(uint32_t ring_bytes, uint32_t slots, vdec_ring_layout *l)
{
	if (ring_bytes < VDEC_RING_MIN || ring_bytes > VDEC_RING_MAX || (ring_bytes & (ring_bytes - 1)) || slots < VDEC_SLOTS_MIN || slots > VDEC_MAX_SLOTS)
		return DH_E_INVAL;
	uint32_t dcap = pow2_from(4 * slots + 16), rcap = pow2_from(2 * slots);
	*l = (vdec_ring_layout){ 0 * LINE, 1 * LINE, 2 * LINE, 3 * LINE, 4 * LINE, 5 * LINE, GRAN, 0, 0, dcap, rcap, 0 };
	l->desc_off = l->bs_off + ring_bytes;
	l->rel_off = l->desc_off + dcap * LINE;
	l->total = align_up((uint64_t)l->rel_off + rcap * 8u, VDEC_REGION_GRANULE);
	return DH_OK;
}

uint64_t vdec_rings_total_bytes(uint32_t ring_bytes, uint32_t slots)
{
	vdec_ring_layout l;
	return vdec_rings_layout(ring_bytes, slots, &l) ? 0 : l.total;
}

uint64_t vdec_rings_private_bytes(uint32_t ring_bytes) { return ring_bytes / 2; }

#ifdef DH_TEST_HOOKS
static void (*g_after_peek)(void *);
static void *g_after_peek_arg;
void vdec_rings_test_after_peek(void (*fn)(void *), void *arg)
{
	g_after_peek_arg = arg;
	g_after_peek = fn;
}
unsigned vdec_rings_test_expired(vdec_rings *r) { return atomic_load(&r->expired); }
int vdec_rings_test_poisoned(vdec_rings *r) { return atomic_load(&r->bad); }
#endif

int32_t vdec_rings_create(const vdec_rings_cfg *c, vdec_rings **out)
{
	vdec_ring_layout l;
	*out = NULL;
	if (!c->ring_base || !c->slots_base || !c->space_tx || !c->desc_tx || !c->bitstream.rx || !c->release.rx ||
	    vdec_rings_layout(c->ring_bytes, c->slots, &l) || c->ring_total != l.total)
		return DH_E_INVAL;
	vdec_rings *r = calloc(1, sizeof *r);
	if (!r)
		return DH_E_PROVIDER;
	r->cfg = *c;
	r->buf_bytes = (uint32_t)vdec_rings_private_bytes(c->ring_bytes);
	r->buf = malloc(r->buf_bytes); /* a failure here is the CREATE's, not a poison in a running decode */
	uint8_t *b = c->ring_base;
	if (!r->buf || dh_ring_init_bytes(&r->bs, DH_RING_CONSUMER, (uint32_t *)(b + l.bs_head), (uint32_t *)(b + l.bs_tail), b + l.bs_off,
	    c->ring_bytes, EXTRA) ||
	    dh_ring_init(&r->desc, DH_RING_PRODUCER, (uint32_t *)(b + l.desc_head), (uint32_t *)(b + l.desc_tail), b + l.desc_off, l.desc_cap, LINE) ||
	    dh_ring_init(&r->rel, DH_RING_CONSUMER, (uint32_t *)(b + l.rel_head), (uint32_t *)(b + l.rel_tail), b + l.rel_off, l.rel_cap, 8)) {
		free(r->buf);
		free(r);
		return DH_E_PROVIDER;
	}
	*out = r;
	return DH_OK;
}

void vdec_rings_destroy(vdec_rings *r)
{
	if (!r)
		return;
	free(r->buf);
	free(r);
}

static void poison(vdec_rings *r, int ring) { atomic_fetch_or(&r->bad, ring); }

/* The next record of the bitstream ring, or what it is not. 1: *rec is filled and the record is released. 0: nothing yet. -1: poisoned. */
static int take_record(vdec_rings *r, vdec_rec *rec)
{
	uint8_t extra[EXTRA];
	uint32_t len = 0, ready = 0;
	if (atomic_load(&r->bad) & BAD_BS)
		return -1;
	if (dh_ring_peek(&r->bs, extra, &len, &ready)) {
		poison(r, BAD_BS);
		return -1;
	}
	if (!ready)
		return 0;
#ifdef DH_TEST_HOOKS
	if (g_after_peek)
		g_after_peek(g_after_peek_arg);
#endif
	/* extra and len are private copies from this peek; nothing below reads them from the ring again */
	dh_vdec_record h;
	memset(&h, 0, sizeof h);
	h.len = len;
	memcpy(&h.flags, extra, EXTRA);
	/* The flags are the engine's to judge: a flag it does not know, or FORMAT with another, drops this record and the stream goes on. Only
	 * framing that cannot be trusted (a length, an index) ends it, because then there is no next record to find. */
	if (len > r->buf_bytes || dh_ring_read(&r->bs, r->buf, r->buf_bytes)) {
		poison(r, BAD_BS);
		return -1;
	}
	dh_bell_ring(r->cfg.space_tx); /* after EVERY release */
	int64_t ts = h.timescale;
	*rec = (vdec_rec){ .flags = h.flags, .token = dh_u64(h.token_lo, h.token_hi), .data = r->buf, .len = len,
	    .pts = kCMTimeInvalid, .dts = kCMTimeInvalid };
	if (ts > 0 && ts <= INT32_MAX) {
		rec->pts = CMTimeMake(dh_i64(h.pts_lo, h.pts_hi), (int32_t)ts);
		rec->dts = CMTimeMake(dh_i64(h.dts_lo, h.dts_hi), (int32_t)ts);
	}
	return 1;
}

static int io_pop(void *ctx, vdec_rec *rec, int timeout_ms)
{
	vdec_rings *r = ctx;
	uint64_t end = dh_bell_now_ns() + (timeout_ms > 0 ? (uint64_t)timeout_ms * 1000000u : 0);
	for (;;) {
		int st = take_record(r, rec);
		if (st)
			return st;
		if (atomic_load_explicit(&r->stop, memory_order_acquire) || timeout_ms <= 0)
			return 0;
		uint64_t now = dh_bell_now_ns();
		if (now >= end)
			return 0;
		uint64_t left_ms = (end - now + 999999) / 1000000;
		uint32_t slice_ms = left_ms > SLICE_MS ? SLICE_MS : (uint32_t)left_ms; /* cut to the slice first, then to microseconds */
		int32_t w = dh_bell_wait(r->cfg.bitstream.rx, slice_ms * 1000u);
		if (w == DH_E_TIMEOUT && left_ms > slice_ms)
			atomic_fetch_add(&r->expired, 1);
		if (w == DH_E_HANDLE) /* the port is gone: nobody can ring it, so this is a stop */
			atomic_store(&r->stop, 1);
		/* the stop flag is checked after EVERY return of the wait, also after a timeout: the loop head does it */
	}
}

static void io_wake(void *ctx)
{
	vdec_rings *r = ctx;
	atomic_store_explicit(&r->stop, 1, memory_order_release); /* the flag first, then the messages */
	dh_pbell_wake(&r->cfg.bitstream);
	dh_pbell_wake(&r->cfg.release);
}

static int io_publish(void *ctx, const vdec_desc *d)
{
	vdec_rings *r = ctx;
	if (atomic_load(&r->bad) & BAD_DESC)
		return 0;
	dh_vdec_frame f;
	uint8_t rec[LINE];
	memset(&f, 0, sizeof f);
	f.kind = d->kind;
	f.slot = d->slot;
	f.status = d->status;
	f.host_status = d->host_status;
	f.flags = d->flags;
	if (d->pts.flags & kCMTimeFlags_Valid) {
		dh_set_u64(&f.pts_lo, &f.pts_hi, (uint64_t)d->pts.value);
		f.timescale = (uint32_t)d->pts.timescale;
	}
	dh_set_u64(&f.token_lo, &f.token_hi, d->token);
	f.w = d->w;
	f.h = d->h;
	f.pixel_format = d->pixel_format;
	f.cicp_primaries = d->cicp[0];
	f.cicp_transfer = d->cicp[1];
	f.cicp_matrix = d->cicp[2];
	f.full_range = d->full_range;
	f.n_planes = d->n_planes;
	for (uint32_t i = 0; i < DH_VDEC_MAX_PLANES; i++) {
		f.plane_offset[i] = d->plane_offset[i];
		f.plane_bytes_per_row[i] = d->plane_bpr[i];
		f.plane_height[i] = d->plane_height[i];
	}
	memset(rec, 0, sizeof rec);
	memcpy(rec, &f, sizeof f);
	uint32_t done = 0;
	if (dh_ring_push(&r->desc, rec, 1, &done)) {
		poison(r, BAD_DESC);
		return 0;
	}
	if (!done)
		return 0; /* full: the engine waits, it never drops */
	dh_bell_ring(r->cfg.desc_tx); /* after EVERY publish */
	return 1;
}

static uint32_t io_tail(void *ctx)
{
	vdec_rings *r = ctx;
	uint32_t room = 0;
	if (atomic_load(&r->bad) & BAD_DESC)
		return 0;
	if (dh_ring_avail(&r->desc, &room)) {
		poison(r, BAD_DESC);
		return 0;
	}
	uint32_t tail = r->desc.own - (r->desc.cap - room); /* the guest's tail, checked by avail to only move forward */
	uint32_t n = tail - r->prev_tail;
	r->prev_tail = tail;
	return n;
}

static int io_pop_release(void *ctx, uint32_t *slot, uint32_t *gen)
{
	vdec_rings *r = ctx;
	uint32_t rec[2] = { 0, 0 }, done = 0;
	if (atomic_load(&r->bad) & BAD_REL)
		return 0;
	if (dh_ring_pop(&r->rel, rec, 1, &done)) {
		poison(r, BAD_REL);
		return 0;
	}
	if (!done)
		return 0;
	*slot = rec[0]; /* the engine checks both against its own table: a stale or bad release is counted there, and harms nobody */
	*gen = rec[1];
	return 1;
}

static uint8_t *io_slot(void *ctx, uint32_t slot)
{
	vdec_rings *r = ctx;
	return slot < r->cfg.slots ? r->cfg.slots_base + (uint64_t)slot * r->cfg.slot_bytes : NULL;
}

void vdec_rings_io(vdec_rings *r, vdec_io *io)
{
	*io = (vdec_io){ r, io_pop, io_wake, io_publish, io_tail, io_pop_release, io_slot };
}

int vdec_rings_has_record0(vdec_rings *r)
{
	uint8_t extra[EXTRA];
	uint32_t len = 0, ready = 0;
	if ((atomic_load(&r->bad) & BAD_BS) || dh_ring_peek(&r->bs, extra, &len, &ready) || !ready)
		return 0;
	uint32_t flags;
	memcpy(&flags, extra, 4);
	return flags == DH_VREC_FORMAT && len <= r->buf_bytes;
}

static void *bell_main(void *p)
{
	vdec_rings *r = p;
	while (!atomic_load_explicit(&r->bell_stop, memory_order_acquire)) {
		int32_t w = dh_bell_wait(r->cfg.release.rx, SLICE_MS * 1000u);
		if (w == DH_E_HANDLE)
			break;
		vdec_engine_poke(r->engine); /* also after a timeout: a slice is the backstop for a release whose bell was lost to a full queue */
	}
	atomic_fetch_sub(&g_bell_threads, 1);
	return NULL;
}

int vdec_rings_live_threads(void)
{
	return atomic_load(&g_bell_threads);
}

int32_t vdec_rings_bind(vdec_rings *r, vdec_engine *e)
{
	r->engine = e;
	atomic_fetch_add(&g_bell_threads, 1);
	if (pthread_create(&r->bell, NULL, bell_main, r)) {
		atomic_fetch_sub(&g_bell_threads, 1);
		return DH_E_PROVIDER;
	}
	r->bell_up = 1;
	return DH_OK;
}

void vdec_rings_unbind(vdec_rings *r)
{
	if (!r->bell_up)
		return;
	atomic_store_explicit(&r->bell_stop, 1, memory_order_release);
	dh_pbell_wake(&r->cfg.release);
	pthread_join(r->bell, NULL);
	r->bell_up = 0;
}
