// SPDX-License-Identifier: GPL-3.0-only
// dh_evq: the events that wait for room in a window's ring, and the geometry that decides how their positions are clamped. Pure: no
// ring, no Mach, no locks; the caller serialises (the window's event queue) and supplies the push function that fills the real ring.
#ifndef DH_EVQ_H
#define DH_EVQ_H
#include <stdint.h>
#include "darlinghost.h"

#define DHQ_MAX 4096u
enum { DHQ_OK = 0, DHQ_OVERFLOW = 1 };

typedef struct dhq_geom { uint32_t w, h, scale_pct; } dhq_geom;
typedef struct dhq {
	dhq_geom told;                // what the guest was last told: positions are clamped to it, at the moment they are queued
	uint32_t max_w, max_h, head, count;
	int blocked;                  // the last flush found the ring full, so what is queued now is waiting for room
	int done_pending; uint32_t done_count, done_x, done_time_lo, done_time_hi;
	dh_event ev[DHQ_MAX];
} dhq;

static inline void dhq_init(dhq *q, uint32_t w, uint32_t h, uint32_t scale_pct, uint32_t max_w, uint32_t max_h) {
	*q = (dhq){ .told = { w, h, scale_pct }, .max_w = max_w, .max_h = max_h };
}
static inline uint32_t dhq_clampd(uint32_t v, uint32_t max) { return v < 1 ? 1 : v > max ? max : v; }

// Pointer events: top-left origin, inside the told size. INSIDE is the caller's business and already set.
static inline void dhq_clamp(dh_event *e, const dhq_geom *g) {
	if (e->type < DH_EV_MOUSE_MOVE || e->type > DH_EV_MOUSE_DRAG) return;
	e->x = e->x < 0 ? 0 : e->x >= (int32_t)g->w ? (int32_t)g->w - 1 : e->x;
	e->y = e->y < 0 ? 0 : e->y >= (int32_t)g->h ? (int32_t)g->h - 1 : e->y;
}
// A move or drag replaces the last waiting entry when that has the same type and button, and never anything further back.
static inline int dhq_joins(const dhq *q, const dh_event *e) {
	if (!q->blocked || q->count == 0 || (e->type != DH_EV_MOUSE_MOVE && e->type != DH_EV_MOUSE_DRAG)) return 0;
	const dh_event *l = &q->ev[(q->head + q->count - 1) % DHQ_MAX];
	return l->type == e->type && l->code == e->code;
}
static inline int dhq_append(dhq *q, const dh_event *e) {
	if (q->count >= DHQ_MAX) return DHQ_OVERFLOW;
	q->ev[(q->head + q->count) % DHQ_MAX] = *e;
	q->count++;
	return DHQ_OK;
}
// DHQ_OVERFLOW: the window already has DHQ_MAX events waiting; the caller closes the connection.
static inline int dhq_push(dhq *q, const dh_event *ev) {
	dh_event e = *ev;
	dhq_clamp(&e, &q->told);
	if (dhq_joins(q, &e)) { q->ev[(q->head + q->count - 1) % DHQ_MAX] = e; return DHQ_OK; }
	return dhq_append(q, &e);
}
// A size or scale to tell the guest. Clamped to the maximum; no event if it is what the guest was already told. Returns 1 if queued.
static inline int dhq_resize(dhq *q, uint32_t w, uint32_t h, uint32_t scale_pct, uint64_t time_ns) {
	dhq_geom g = { dhq_clampd(w, q->max_w), dhq_clampd(h, q->max_h), scale_pct };
	if (g.w == q->told.w && g.h == q->told.h && g.scale_pct == q->told.scale_pct) return 0;
	q->told = g;
	dh_event e = { DH_EV_RESIZE, 0, (int32_t)g.w, (int32_t)g.h, g.scale_pct, 0, (uint32_t)time_ns, (uint32_t)(time_ns >> 32) };
	return dhq_append(q, &e) == DHQ_OK ? 1 : -1;
}
// An accepted FRAME: the told size becomes the window's size at the told scale. No event, the scale stays.
static inline void dhq_frame(dhq *q, uint32_t w, uint32_t h) { q->told.w = dhq_clampd(w, q->max_w); q->told.h = dhq_clampd(h, q->max_h); }
// One number per window, the newest: it replaces a count that has not been delivered yet. x is the window handle for a test driver.
static inline void dhq_done(dhq *q, uint32_t count, uint32_t x, uint64_t time_ns) {
	q->done_count = count; q->done_x = x; q->done_time_lo = (uint32_t)time_ns; q->done_time_hi = (uint32_t)(time_ns >> 32); q->done_pending = 1;
}

typedef int (*dhq_push_fn)(void *ctx, const dh_event *ev); // 1: it went into the ring, 0: the ring is full
// Moves what fits into the ring, oldest first, then the present-done. Stops at the first refusal, which marks what remains as waiting.
// Returns the number delivered. dhq_waiting() says whether another try is needed.
static inline uint32_t dhq_flush(dhq *q, dhq_push_fn push, void *ctx) {
	uint32_t n = 0;
	while (q->count > 0) {
		if (!push(ctx, &q->ev[q->head])) { q->blocked = 1; return n; }
		q->head = (q->head + 1) % DHQ_MAX; q->count--; n++;
	}
	q->blocked = 0;
	if (q->done_pending) {
		dh_event e = { DH_EV_PRESENT_DONE, 0, (int32_t)q->done_x, 0, q->done_count, 0, q->done_time_lo, q->done_time_hi };
		if (push(ctx, &e)) { q->done_pending = 0; n++; }
	}
	return n;
}
static inline int dhq_waiting(const dhq *q) { return q->count > 0 || q->done_pending; }
#endif
