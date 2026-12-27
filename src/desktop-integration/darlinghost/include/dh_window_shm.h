// SPDX-License-Identifier: GPL-3.0-only
// dh_window_shm: layout of the region one window shares with the provider, its lock, and the pure frame functions on it.
// Guest and host both use it, so: only uint32 fields, no libc beyond <stdint.h> and <stddef.h>, no clock and no page size.
// Everything in the region is written by the guest, so the provider copies each field once into a private value and checks that.
#ifndef DH_WINDOW_SHM_H
#define DH_WINDOW_SHM_H
#include <stdint.h>
#include <stddef.h>
#include "darlinghost.h"

#define DHW_RING_N 256u
#define DHW_OFF_LOCK 0u
#define DHW_OFF_STATE 128u
#define DHW_OFF_HEAD 256u
#define DHW_OFF_TAIL 384u
#define DHW_OFF_EVENTS 1024u
// Where the pixels start; a queue (win 0) is only this many bytes. It is the 16 KiB region unit audio names, not the host page size.
#define DHW_OFF_PIXELS 16384u /* arch-lint: not-page */
#define DHW_MAX_DIM 4096u

// All words little-endian. head and tail are the event ring's free-running indices, kept here only to fix their offsets.
typedef struct dhw_region {
	uint32_t lock, pad0[31];
	uint32_t w, h, scale_pct, present_count, x0, y0, x1, y1, notify, pad1[23];
	uint32_t head, pad2[31];
	uint32_t tail, pad3[159];
	dh_event events[DHW_RING_N];
	uint32_t pad4[1792];
} dhw_region;

DH_STATIC_ASSERT(offsetof(dhw_region, lock) == DHW_OFF_LOCK && offsetof(dhw_region, w) == DHW_OFF_STATE, region_lock_state);
DH_STATIC_ASSERT(offsetof(dhw_region, present_count) == 140 && offsetof(dhw_region, x0) == 144 && offsetof(dhw_region, notify) == 160, region_state_fields);
DH_STATIC_ASSERT(offsetof(dhw_region, head) == DHW_OFF_HEAD && offsetof(dhw_region, tail) == DHW_OFF_TAIL, region_ring_indices);
DH_STATIC_ASSERT(offsetof(dhw_region, events) == DHW_OFF_EVENTS && sizeof(dhw_region) == DHW_OFF_PIXELS, region_events_size);
DH_STATIC_ASSERT(DHW_OFF_EVENTS + DHW_RING_N * sizeof(dh_event) == 9216, region_events_end);

enum { DHW_LOCK_FREE = 0, DHW_LOCK_GUEST = 1, DHW_LOCK_PROVIDER = 2 };
enum { DHW_TAKEN = 0, DHW_BUSY = 1, DHW_BAD = 2 };

// Tests replace these to count reads and to run code in the middle of a copy.
#ifndef DHW_LOAD
#define DHW_LOAD(p) __atomic_load_n((p), __ATOMIC_RELAXED)
#endif
#ifndef DHW_COPY
#define DHW_COPY(d, s, n) __builtin_memcpy((d), (s), (n))
#endif
#define DHW_STORE(p, v) __atomic_store_n((p), (v), __ATOMIC_RELAXED)

typedef struct dhw_frame { uint32_t w, h, scale_pct, count, x0, y0, x1, y1, notify; } dhw_frame;
// How long a guest waits for the lock: at most max_tries tries, pause() between them (spin, yield, sleep: the caller's ladder).
typedef struct dhw_wait { uint32_t max_tries; void (*pause)(uint32_t try, void *ctx); void *ctx; } dhw_wait;

static inline uint32_t dhw_stride(uint32_t max_w) { return (max_w * 4u + 63u) & ~63u; }
// 0 for dimensions outside 1..DHW_MAX_DIM, else the exact byte size of a window region (a queue needs DHW_OFF_PIXELS).
static inline uint32_t dhw_region_bytes(uint32_t max_w, uint32_t max_h) {
	if (max_w < 1 || max_w > DHW_MAX_DIM || max_h < 1 || max_h > DHW_MAX_DIM) return 0;
	return DHW_OFF_PIXELS + dhw_stride(max_w) * max_h;
}

static inline int dhw_lock_try(dhw_region *r, uint32_t who) {
	uint32_t e = DHW_LOCK_FREE;
	return __atomic_compare_exchange_n(&r->lock, &e, who, 0, __ATOMIC_ACQUIRE, __ATOMIC_RELAXED);
}
// Releases only a lock that is still ours; a word the guest overwrote stays as it is.
static inline void dhw_unlock(dhw_region *r, uint32_t who) {
	uint32_t e = who;
	__atomic_compare_exchange_n(&r->lock, &e, DHW_LOCK_FREE, 0, __ATOMIC_RELEASE, __ATOMIC_RELAXED);
}
static inline int32_t dhw_lock_wait(dhw_region *r, uint32_t who, const dhw_wait *wt) {
	for (uint32_t i = 0; i < wt->max_tries; i++) {
		if (dhw_lock_try(r, who)) return DH_OK;
		if (wt->pause) wt->pause(i, wt->ctx);
	}
	return DH_E_TIMEOUT;
}

static inline int dhw_scale_ok(uint32_t s) { return s >= 50 && s <= 400; }

static inline void dhw_copy_rect(uint8_t *dst, uint32_t dst_stride, const uint8_t *src, uint32_t src_stride, uint32_t x, uint32_t y, uint32_t w, uint32_t h) {
	for (uint32_t j = y; j < y + h; j++) DHW_COPY(dst + (size_t)j * dst_stride + (size_t)x * 4, src + (size_t)j * src_stride + (size_t)x * 4, (size_t)w * 4);
}

// Guest side: one present. Checks everything first (a failure presents nothing), takes the lock, copies, updates the state, releases.
// The whole frame is copied when it is the first, or the size or scale differ from the region's; otherwise only the rects.
// n_rects 0 is a whole frame. The pending damage box is merged, and notify is OR-ed, until the provider takes them.
static inline int32_t dhw_publish(dhw_region *r, uint32_t max_w, uint32_t max_h, const dh_present_desc *d, const void *src, uint32_t src_bytes,
                                  const dh_rect *rects, uint32_t n_rects, uint32_t notify, const dhw_wait *wt) {
	if (n_rects > 0 && !rects) return DH_E_INVAL;
	if (n_rects > DH_MAX_RECTS) return DH_E_LIMIT;
	uint32_t w = d->w, h = d->h, sp = d->stride_px;
	if (!dhw_region_bytes(max_w, max_h) || w < 1 || w > max_w || h < 1 || h > max_h || sp < w || !dhw_scale_ok(d->scale_pct)) return DH_E_INVAL;
	if ((((uint64_t)(h - 1) * sp + w) * 4) > src_bytes) return DH_E_INVAL;
	for (uint32_t i = 0; i < n_rects; i++) {
		const dh_rect *q = &rects[i];
		if (q->w <= 0 || q->h <= 0 || q->x < 0 || q->y < 0 || (int64_t)q->x + q->w > w || (int64_t)q->y + q->h > h) return DH_E_INVAL;
	}
	int32_t st = dhw_lock_wait(r, DHW_LOCK_GUEST, wt);
	if (st != DH_OK) return st;
	uint8_t *px = (uint8_t *)r + DHW_OFF_PIXELS;
	uint32_t ds = dhw_stride(max_w), ss = sp * 4;
	uint32_t cw = DHW_LOAD(&r->w), ch = DHW_LOAD(&r->h), cs = DHW_LOAD(&r->scale_pct);
	uint32_t bx0 = DHW_LOAD(&r->x0), by0 = DHW_LOAD(&r->y0), bx1 = DHW_LOAD(&r->x1), by1 = DHW_LOAD(&r->y1);
	int full = n_rects == 0 || cw != w || ch != h || cs != d->scale_pct || cw == 0;
	uint32_t x0 = 0, y0 = 0, x1 = w, y1 = h;
	if (full) dhw_copy_rect(px, ds, (const uint8_t *)src, ss, 0, 0, w, h);
	else {
		x0 = w; y0 = h; x1 = 0; y1 = 0;
		for (uint32_t i = 0; i < n_rects; i++) {
			uint32_t qx = (uint32_t)rects[i].x, qy = (uint32_t)rects[i].y, qw = (uint32_t)rects[i].w, qh = (uint32_t)rects[i].h;
			dhw_copy_rect(px, ds, (const uint8_t *)src, ss, qx, qy, qw, qh);
			if (qx < x0) x0 = qx;
			if (qy < y0) y0 = qy;
			if (qx + qw > x1) x1 = qx + qw;
			if (qy + qh > y1) y1 = qy + qh;
		}
		if (bx0 | by0 | bx1 | by1) { // a box the provider has not taken yet; one that is not inside the frame means the whole frame
			if (bx0 < bx1 && by0 < by1 && bx1 <= w && by1 <= h) {
				if (bx0 < x0) x0 = bx0;
				if (by0 < y0) y0 = by0;
				if (bx1 > x1) x1 = bx1;
				if (by1 > y1) y1 = by1;
			} else { x0 = 0; y0 = 0; x1 = w; y1 = h; }
		}
	}
	DHW_STORE(&r->w, w); DHW_STORE(&r->h, h); DHW_STORE(&r->scale_pct, d->scale_pct);
	DHW_STORE(&r->x0, x0); DHW_STORE(&r->y0, y0); DHW_STORE(&r->x1, x1); DHW_STORE(&r->y1, y1);
	if (notify) DHW_STORE(&r->notify, DHW_LOAD(&r->notify) | 1u);
	DHW_STORE(&r->present_count, DHW_LOAD(&r->present_count) + 1u);
	dhw_unlock(r, DHW_LOCK_GUEST);
	return DH_OK;
}

// Provider side: one try, never waits. Copies each field once, clears the box and notify, checks the copy against the provider's own
// limits and clips the box to the frame. DHW_BAD still consumes the box; out is then not to be used except for count.
static inline int dhw_take(dhw_region *r, uint32_t max_w, uint32_t max_h, dhw_frame *out) {
	if (!dhw_lock_try(r, DHW_LOCK_PROVIDER)) return DHW_BUSY;
	dhw_frame f;
	f.w = DHW_LOAD(&r->w); f.h = DHW_LOAD(&r->h); f.scale_pct = DHW_LOAD(&r->scale_pct); f.count = DHW_LOAD(&r->present_count);
	f.x0 = DHW_LOAD(&r->x0); f.y0 = DHW_LOAD(&r->y0); f.x1 = DHW_LOAD(&r->x1); f.y1 = DHW_LOAD(&r->y1); f.notify = DHW_LOAD(&r->notify);
	DHW_STORE(&r->x0, 0); DHW_STORE(&r->y0, 0); DHW_STORE(&r->x1, 0); DHW_STORE(&r->y1, 0); DHW_STORE(&r->notify, 0);
	dhw_unlock(r, DHW_LOCK_PROVIDER);
	f.notify = f.notify != 0;
	if (f.x1 > f.w) f.x1 = f.w;
	if (f.y1 > f.h) f.y1 = f.h;
	if (f.x0 >= f.x1 || f.y0 >= f.y1) f.x0 = f.y0 = f.x1 = f.y1 = 0;
	*out = f;
	return f.w < 1 || f.w > max_w || f.h < 1 || f.h > max_h || !dhw_scale_ok(f.scale_pct) ? DHW_BAD : DHW_TAKEN;
}

#endif
