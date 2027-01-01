// SPDX-License-Identifier: GPL-3.0-only
// dh_evq: the events that wait for room in a window's ring, and the geometry that decides how their positions are clamped. Pure: no
// ring, no Mach, no locks; the caller serialises (the window's event queue) and supplies the push function that fills the real ring.
#ifndef DH_EVQ_H
#define DH_EVQ_H
#include <stdint.h>
#include "darlinghost.h"

// The same text as darlinghost.h of the audio lane; defined here until this branch is restacked onto it.
#ifndef DH_SCROLL_CODE
#define DH_SCROLL_CODE(dx, dy) (((uint32_t)(uint16_t)(dx) << 16) | (uint16_t)(dy))
#define DH_SCROLL_DX(code) ((int32_t)(int16_t)((uint32_t)(code) >> 16))
#define DH_SCROLL_DY(code) ((int32_t)(int16_t)((uint32_t)(code) & 0xffffu))
#endif

#define DHQ_MAX 4096u
#define DHQ_DONE_MAX 32u // windows that may report to one queue: the core's limit of channels per connection
// Every function that can refuse returns 0 or DHQ_OVERFLOW: the caller closes the connection.
enum { DHQ_OK = 0, DHQ_OVERFLOW = 1 };

typedef struct dhq_geom { uint32_t w, h, scale_pct; } dhq_geom;
typedef struct dhq {
	dhq_geom told;                // what the guest was last told: positions are clamped to it, at the moment they are queued
	uint32_t max_w, max_h, head, count;
	uint32_t n_resize;            // RESIZE events among the waiting ones
	int blocked;                  // the last flush found the ring full, so what is queued now is waiting for room
	uint32_t n_done; // present-done reports waiting, oldest first; one per window handle (done[].x), always the newest count
	struct { uint32_t x, count, time_lo, time_hi; } done[DHQ_DONE_MAX];
	dh_event ev[DHQ_MAX];
} dhq;

static inline void dhq_init(dhq *q, uint32_t w, uint32_t h, uint32_t scale_pct, uint32_t max_w, uint32_t max_h) {
	__builtin_memset(q, 0, sizeof *q);
	q->told.w = w; q->told.h = h; q->told.scale_pct = scale_pct; q->max_w = max_w; q->max_h = max_h;
}
static inline uint32_t dhq_clampd(uint32_t v, uint32_t max) { return v < 1 ? 1 : v > max ? max : v; }

// Pointer events, scrolling included (its amounts are in code): top-left origin, inside the told size. INSIDE is the caller's business and already set.
static inline void dhq_clamp(dh_event *e, const dhq_geom *g) {
	if (e->type < DH_EV_MOUSE_MOVE || e->type > DH_EV_SCROLL) return;
	e->x = e->x < 0 ? 0 : e->x >= (int32_t)g->w ? (int32_t)g->w - 1 : e->x;
	e->y = e->y < 0 ? 0 : e->y >= (int32_t)g->h ? (int32_t)g->h - 1 : e->y;
}
static inline dh_event *dhq_last(dhq *q) { return &q->ev[(q->head + q->count - 1) % DHQ_MAX]; }
#define DHQ_SCAN 8u // how far back a join may look, over the kinds it may pass
// Removes the waiting entry at idx (counted from the head); the ones after it move up.
static inline void dhq_remove(dhq *q, uint32_t idx) {
	for (uint32_t i = idx; i + 1 < q->count; i++) q->ev[(q->head + i) % DHQ_MAX] = q->ev[(q->head + i + 1) % DHQ_MAX];
	q->count--;
}
// The waiting entry a move, drag or scroll may join, or -1. A move or drag joins the last waiting entry of its type and button, looking back
// over scrolls only. A scroll joins the last waiting scroll with the same mods, looking back over moves and drags only. Never over a key,
// a button, a RESIZE or anything else: what matters in the order stays. Only while the ring is full (blocked).
static inline int32_t dhq_join_at(const dhq *q, const dh_event *e) {
	int move = e->type == DH_EV_MOUSE_MOVE || e->type == DH_EV_MOUSE_DRAG;
	if (!q->blocked || (!move && e->type != DH_EV_SCROLL)) return -1;
	for (uint32_t k = 0; k < DHQ_SCAN && k < q->count; k++) {
		uint32_t idx = q->count - 1 - k;
		const dh_event *l = &q->ev[(q->head + idx) % DHQ_MAX];
		if (move) { if (l->type == e->type && l->code == e->code) return (int32_t)idx; if (l->type != DH_EV_SCROLL) return -1; }
		else { if (l->type == DH_EV_SCROLL) return l->mods == e->mods ? (int32_t)idx : -1; if (l->type != DH_EV_MOUSE_MOVE && l->type != DH_EV_MOUSE_DRAG) return -1; }
	}
	return -1;
}
static inline int32_t dhq_sat16(int32_t v) { return v < -32768 ? -32768 : v > 32767 ? 32767 : v; }
// P2: while the ring is full a repeated key and its text are dropped; the key-up still comes.
static inline int dhq_drops(const dhq *q, const dh_event *e) {
	return q->blocked && (e->type == DH_EV_KEY_DOWN || e->type == DH_EV_TEXT) && (e->flags & DH_EVF_REPEAT);
}
static inline int dhq_append(dhq *q, const dh_event *e) {
	if (q->count >= DHQ_MAX) return DHQ_OVERFLOW;
	q->ev[(q->head + q->count) % DHQ_MAX] = *e;
	q->count++;
	return DHQ_OK;
}
// P2: a RESIZE replaces a waiting last RESIZE (it needs no room then), otherwise it is appended.
static inline int dhq_put_resize(dhq *q, const dh_event *e) {
	if (q->blocked && q->count > 0 && dhq_last(q)->type == DH_EV_RESIZE) { *dhq_last(q) = *e; return DHQ_OK; }
	if (dhq_append(q, e) != DHQ_OK) return DHQ_OVERFLOW;
	q->n_resize++;
	return DHQ_OK;
}
// P2: of the waiting MOVEs only one is kept, with the newest position, wherever it waits: resizing at the left edge sends RESIZE and MOVE in turn.
static inline int dhq_move_joins(dhq *q, const dh_event *e) {
	if (!q->blocked || e->type != DH_EV_MOVE) return 0;
	for (uint32_t i = 0; i < q->count; i++) {
		dh_event *w = &q->ev[(q->head + i) % DHQ_MAX];
		if (w->type == DH_EV_MOVE) { *w = *e; return 1; }
	}
	return 0;
}
// A size or scale to tell the guest. Clamped to the maximum; no event if it is what the guest was already told.
static inline int dhq_resize(dhq *q, uint32_t w, uint32_t h, uint32_t scale_pct, uint64_t time_ns) {
	dhq_geom g = { dhq_clampd(w, q->max_w), dhq_clampd(h, q->max_h), scale_pct };
	if (g.w == q->told.w && g.h == q->told.h && g.scale_pct == q->told.scale_pct) return DHQ_OK;
	dh_event e = { DH_EV_RESIZE, 0, (int32_t)g.w, (int32_t)g.h, g.scale_pct, 0, (uint32_t)time_ns, (uint32_t)(time_ns >> 32) };
	if (dhq_put_resize(q, &e) != DHQ_OK) return DHQ_OVERFLOW;
	q->told = g;
	return DHQ_OK;
}
// DHQ_OVERFLOW: the window already has DHQ_MAX events waiting; the caller closes the connection. A RESIZE is a dhq_resize.
static inline int dhq_push(dhq *q, const dh_event *ev) {
	dh_event e = *ev;
	if (e.type == DH_EV_RESIZE) return dhq_resize(q, e.x < 0 ? 0 : (uint32_t)e.x, e.y < 0 ? 0 : (uint32_t)e.y, e.code, dh_u64(e.time_lo, e.time_hi));
	dhq_clamp(&e, &q->told);
	if (dhq_drops(q, &e)) return DHQ_OK;
	if (dhq_move_joins(q, &e)) return DHQ_OK; // a window MOVE: only the newest waits
	int32_t at = dhq_join_at(q, &e);
	if (at >= 0) {
		if (e.type == DH_EV_SCROLL) { // the amounts add up, each axis limited to int16; the position and flags are the newest
			const dh_event *l = &q->ev[(q->head + (uint32_t)at) % DHQ_MAX];
			int32_t dx = dhq_sat16(DH_SCROLL_DX(l->code) + DH_SCROLL_DX(e.code)), dy = dhq_sat16(DH_SCROLL_DY(l->code) + DH_SCROLL_DY(e.code));
			dhq_remove(q, (uint32_t)at);
			if (dx == 0 && dy == 0) return DHQ_OK; // cancelled out: nothing to send
			e.code = DH_SCROLL_CODE(dx, dy);
		} else dhq_remove(q, (uint32_t)at);
	}
	return dhq_append(q, &e);
}
// An accepted FRAME: the told size becomes the window's size at the told scale. No event, the scale stays.
static inline void dhq_frame(dhq *q, uint32_t w, uint32_t h) { q->told.w = dhq_clampd(w, q->max_w); q->told.h = dhq_clampd(h, q->max_h); }
// One number per window handle x, the newest: it replaces a count of that window that has not been delivered yet. A driver's queue
// serves several windows, so x is part of the key. DHQ_OVERFLOW when DHQ_DONE_MAX windows are already waiting.
// On DHQ_OVERFLOW the caller closes the driver's connection (this queue's), not the target window's.
static inline int dhq_done(dhq *q, uint32_t count, uint32_t x, uint64_t time_ns) {
	uint32_t i = 0;
	while (i < q->n_done && q->done[i].x != x) i++;
	if (i == q->n_done) { if (i >= DHQ_DONE_MAX) return DHQ_OVERFLOW; q->n_done++; }
	q->done[i].x = x; q->done[i].count = count; q->done[i].time_lo = (uint32_t)time_ns; q->done[i].time_hi = (uint32_t)(time_ns >> 32);
	return DHQ_OK;
}

// P2: an accepted FRAME of a window. The told size becomes the result (w, h at the told scale); the told scale stays. A RESIZE is queued if the
// result is not what was asked for (req_*, at the scale of the call), or if an earlier RESIZE has not been read: one waiting here, or one in
// the ring that the caller found unread (ring_unread, from the ring's tail). Otherwise nothing, so a guest that sets its frame on every RESIZE
// does not loop. DHQ_OVERFLOW: the caller closes the connection, and the told size is unchanged.
static inline int dhq_frame_set(dhq *q, uint32_t req_w, uint32_t req_h, uint32_t req_scale, uint32_t w, uint32_t h, int ring_unread, uint64_t time_ns) {
	dhq_geom g = { dhq_clampd(w, q->max_w), dhq_clampd(h, q->max_h), q->told.scale_pct };
	if (w != req_w || h != req_h || q->told.scale_pct != req_scale || q->n_resize > 0 || ring_unread) {
		dh_event e = { DH_EV_RESIZE, 0, (int32_t)g.w, (int32_t)g.h, g.scale_pct, 0, (uint32_t)time_ns, (uint32_t)(time_ns >> 32) };
		if (dhq_put_resize(q, &e) != DHQ_OK) return DHQ_OVERFLOW;
	}
	q->told = g;
	return DHQ_OK;
}

typedef int (*dhq_push_fn)(void *ctx, const dh_event *ev); // 1: it went into the ring, 0: the ring is full, below 0: the ring is invalid
// Moves what fits into the ring, oldest first, then the present-done reports. Stops at the first refusal, which marks what remains as
// waiting. Returns the number delivered, or the push function's negative result (nothing is then counted as delivered by that call).
// dhq_waiting() says whether another try is needed.
static inline int32_t dhq_flush(dhq *q, dhq_push_fn push, void *ctx) {
	int32_t n = 0, r;
	while (q->count > 0) {
		r = push(ctx, &q->ev[q->head]);
		if (r <= 0) { q->blocked = 1; return r < 0 ? r : n; }
		if (q->ev[q->head].type == DH_EV_RESIZE) q->n_resize--;
		q->head = (q->head + 1) % DHQ_MAX; q->count--; n++;
	}
	q->blocked = 0;
	while (q->n_done > 0) {
		dh_event e = { DH_EV_PRESENT_DONE, 0, (int32_t)q->done[0].x, 0, q->done[0].count, 0, q->done[0].time_lo, q->done[0].time_hi };
		r = push(ctx, &e);
		if (r <= 0) return r < 0 ? r : n;
		for (uint32_t i = 1; i < q->n_done; i++) q->done[i - 1] = q->done[i];
		q->n_done--; n++;
	}
	return n;
}
static inline int dhq_waiting(const dhq *q) { return q->count > 0 || q->n_done > 0; }
#endif
