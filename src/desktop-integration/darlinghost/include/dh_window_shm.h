// SPDX-License-Identifier: GPL-3.0-only
// dh_window_shm: layout of the region one window shares with the provider, its lock, and the pure frame functions on it.
// Guest and host both use it, so: only uint32 fields, no libc beyond <stdint.h> and <stddef.h>, no clock and no page size.
// Everything in the region is written by the guest, so the provider copies each field once into a private value and checks that.
// Words are native-endian, which is little-endian on every host that maps the region; a big-endian guest goes through the host-side client.
#ifndef DH_WINDOW_SHM_H
#define DH_WINDOW_SHM_H
#include <stdint.h>
#include <stddef.h>
#include "darlinghost.h"
#include "dh_shared.h" // dh_shared_out: the provider reads guest memory only through it

#if !defined(__BYTE_ORDER__) || __BYTE_ORDER__ != __ORDER_LITTLE_ENDIAN__
#error "dh_window_shm.h is little-endian only: the region is shared as native words"
#endif

#define DHW_RING_N 256u
#define DHW_OFF_LOCK 0u
#define DHW_OFF_STATE 128u
#define DHW_OFF_HEAD 256u
#define DHW_OFF_TAIL 384u
#define DHW_OFF_EVENTS 1024u
// Where the pixels start; a queue (win 0) is only this many bytes. It is the 16 KiB region unit audio names, not the host page size.
#define DHW_OFF_PIXELS 16384u /* arch-lint: not-page */
#define DHW_MAX_DIM 4096u

// head and tail are the event ring's free-running indices, kept here only to fix their offsets.
typedef struct dhw_region {
	uint32_t lock_g, pad0[15]; // the guest side's word: written only by the guest side
	uint32_t lock_p, pad0b[15]; // the provider's word: written only by the provider; one cache line each
	uint32_t w, h, scale_pct, present_count, x0, y0, x1, y1, notify, pad1[23];
	uint32_t head, pad2[31];
	uint32_t tail, pad3[159];
	dh_event events[DHW_RING_N];
	uint32_t pad4[1792];
} dhw_region;

DH_STATIC_ASSERT(offsetof(dhw_region, lock_g) == DHW_OFF_LOCK && offsetof(dhw_region, lock_p) == DHW_OFF_LOCK + 64 && offsetof(dhw_region, w) == DHW_OFF_STATE, region_lock_state);
DH_STATIC_ASSERT(offsetof(dhw_region, present_count) == 140 && offsetof(dhw_region, x0) == 144 && offsetof(dhw_region, notify) == 160, region_state_fields);
DH_STATIC_ASSERT(offsetof(dhw_region, head) == DHW_OFF_HEAD && offsetof(dhw_region, tail) == DHW_OFF_TAIL, region_ring_indices);
DH_STATIC_ASSERT(offsetof(dhw_region, events) == DHW_OFF_EVENTS && sizeof(dhw_region) == DHW_OFF_PIXELS, region_events_size);
DH_STATIC_ASSERT(DHW_OFF_EVENTS + DHW_RING_N * sizeof(dh_event) == 9216, region_events_end);

enum { DHW_LOCK_FREE = 0, DHW_LOCK_GUEST = 1, DHW_LOCK_PROVIDER = 2 };
enum { DHW_TAKEN = 0, DHW_BUSY = 1, DHW_BAD = 2, DHW_NONE = 3 }; // NONE: nothing has been presented yet

// Tests replace these to count reads and to run code in the middle of a copy.
#ifndef DHW_LOAD
#define DHW_LOAD(p) __atomic_load_n((p), __ATOMIC_RELAXED)
#endif
#ifndef __has_feature
#define __has_feature(x) 0
#endif
#if defined(__SANITIZE_THREAD__) || __has_feature(thread_sanitizer)
// ThreadSanitizer does not see what libc's memcpy writes, so under it the copy is a loop it can instrument.
static inline void dhw_copy_bytes(void *d, const void *s, size_t n) {
	volatile uint8_t *dd = (volatile uint8_t *)d;
	const volatile uint8_t *ss = (const volatile uint8_t *)s;
	for (size_t i = 0; i < n; i++) dd[i] = ss[i];
}
#define DHW_COPY_DEFAULT(d, s, n) dhw_copy_bytes((d), (s), (n))
#else
#define DHW_COPY_DEFAULT(d, s, n) __builtin_memcpy((d), (s), (n))
#endif
#ifndef DHW_COPY
#define DHW_COPY(d, s, n) DHW_COPY_DEFAULT((d), (s), (n))
#endif
#define DHW_STORE(p, v) __atomic_store_n((p), (v), __ATOMIC_RELAXED)

typedef struct dhw_frame { uint32_t w, h, scale_pct, count, x0, y0, x1, y1, notify; } dhw_frame;
// How long a guest waits for the lock: at most max_tries tries, pause() between them (spin, yield, sleep: the caller's ladder).
// pause returns 0 to go on, or a status (DH_E_PROVIDER_GONE after a failed ping) that ends the wait and is returned.
typedef struct dhw_wait { uint32_t max_tries; int32_t (*pause)(uint32_t attempt, void *ctx); void *ctx; } dhw_wait;

static inline uint32_t dhw_stride(uint32_t max_w) { return (max_w * 4u + 63u) & ~63u; }
// 0 for dimensions outside 1..DHW_MAX_DIM, else the exact byte size of a window region (a queue needs DHW_OFF_PIXELS).
static inline uint32_t dhw_region_bytes(uint32_t max_w, uint32_t max_h) {
	if (max_w < 1 || max_w > DHW_MAX_DIM || max_h < 1 || max_h > DHW_MAX_DIM) return 0;
	return DHW_OFF_PIXELS + dhw_stride(max_w) * max_h;
}

// The lock: two words, each written only by its own side, with natural-size aligned loads and stores (no read-modify-write: a guest may
// change the cache mode of this memory, and then a compare-exchange in the provider ends it). A side sets its word, a full fence, then looks at
// the other word; it enters only if that is 0. So both cannot enter; both starting at once ends with the provider backing off and the guest
// waiting until the provider's word is 0 (the provider never waits for the guest, and the guest keeps its word set while it waits, so it
// gets in). EACH WORD HAS ONE HOLDER AT A TIME: one presenting thread of the guest at a time (the client holds a mutex for each window, and darlinghost.h
// allows one presenting thread for each channel), and only the provider's draw path holds lock_p. A reader that is neither writes no word (dhw_readback).
// The load of the other word is an acquire, so that the data written before the other side's release is seen. Under
// ThreadSanitizer, which does not model fences, the set and the load are sequentially consistent accesses instead.
#if defined(__SANITIZE_THREAD__) || __has_feature(thread_sanitizer)
#define DHW_FENCE() ((void)0)
#define DHW_SET_OWN(p) __atomic_store_n((p), 1u, __ATOMIC_SEQ_CST)
#define DHW_LOAD_OTHER(p) __atomic_load_n((p), __ATOMIC_SEQ_CST)
#else
#define DHW_FENCE() __atomic_thread_fence(__ATOMIC_SEQ_CST)
#define DHW_SET_OWN(p) __atomic_store_n((p), 1u, __ATOMIC_RELAXED)
#define DHW_LOAD_OTHER(p) __atomic_load_n((p), __ATOMIC_ACQUIRE)
#endif
static inline uint32_t *dhw_own_word(dhw_region *r, uint32_t who) { return who == DHW_LOCK_PROVIDER ? &r->lock_p : &r->lock_g; }
static inline uint32_t *dhw_other_word(dhw_region *r, uint32_t who) { return who == DHW_LOCK_PROVIDER ? &r->lock_g : &r->lock_p; }
// One try, never waits. who is DHW_LOCK_PROVIDER or DHW_LOCK_GUEST (any other value counts as the guest side). Any value but 0 in the other
// word means held.
static inline int dhw_lock_try(dhw_region *r, uint32_t who) {
	uint32_t *own = dhw_own_word(r, who);
	DHW_SET_OWN(own);
	DHW_FENCE();
	if (!DHW_LOAD_OTHER(dhw_other_word(r, who))) return 1;
	__atomic_store_n(own, 0u, __ATOMIC_RELEASE);
	return 0;
}
// Releases our own word.
static inline void dhw_unlock(dhw_region *r, uint32_t who) { __atomic_store_n(dhw_own_word(r, who), 0u, __ATOMIC_RELEASE); }
// Guest side: sets our word, then waits for the other one to be 0: at most max_tries looks, pause() between them. The word stays set while waiting. On a
// timeout or a status from pause it is cleared again.
static inline int32_t dhw_lock_wait(dhw_region *r, uint32_t who, const dhw_wait *wt) {
	uint32_t *own = dhw_own_word(r, who), *other = dhw_other_word(r, who);
	if (who == DHW_LOCK_PROVIDER) { // the provider side only tries, and backs off after every try: two waiting sides would never meet
		for (uint32_t i = 0; i < wt->max_tries; i++) {
			if (dhw_lock_try(r, who)) return DH_OK;
			if (wt->pause) { int32_t st = wt->pause(i, wt->ctx); if (st != DH_OK) return st; }
		}
		return DH_E_TIMEOUT;
	}
	DHW_SET_OWN(own);
	DHW_FENCE();
	for (uint32_t i = 0; i < wt->max_tries; i++) {
		if (!DHW_LOAD_OTHER(other)) return DH_OK;
		if (wt->pause) { int32_t st = wt->pause(i, wt->ctx); if (st != DH_OK) { __atomic_store_n(own, 0u, __ATOMIC_RELEASE); return st; } }
	}
	__atomic_store_n(own, 0u, __ATOMIC_RELEASE);
	return DH_E_TIMEOUT;
}

static inline int dhw_scale_ok(uint32_t s) { return s >= 50 && s <= 400; }

// Rows of BGRA out of one row of the window's pixel order. 0 for an unknown order or alpha mode.
static inline int dhw_row_to_bgra(uint8_t *dst, const uint8_t *src, uint32_t w, uint32_t order, uint32_t alpha) {
	if ((order != DH_PIX_BGRA_LE && order != DH_PIX_ARGB_BE) || (alpha != DH_ALPHA_PREMUL && alpha != DH_ALPHA_OPAQUE_X)) return 0;
	for (uint32_t i = 0; i < w; i++) {
		const uint8_t *s = src + (size_t)i * 4;
		uint8_t b, g, r, a;
		if (order == DH_PIX_BGRA_LE) { b = s[0]; g = s[1]; r = s[2]; a = s[3]; }
		else { a = s[0]; r = s[1]; g = s[2]; b = s[3]; }
		dst[i * 4 + 0] = b; dst[i * 4 + 1] = g; dst[i * 4 + 2] = r; dst[i * 4 + 3] = alpha == DH_ALPHA_OPAQUE_X ? 255 : a;
	}
	return 1;
}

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
	dh_present_desc dd = *d; // the caller's threads may change d and rects while we wait for the lock: only these copies are used
	dh_rect lr[DH_MAX_RECTS];
	for (uint32_t i = 0; i < n_rects; i++) lr[i] = rects[i];
	uint32_t w = dd.w, h = dd.h, sp = dd.stride_px;
	if (!dhw_region_bytes(max_w, max_h) || w < 1 || w > max_w || h < 1 || h > max_h || sp < w || !dhw_scale_ok(dd.scale_pct)) return DH_E_INVAL;
	if ((((uint64_t)(h - 1) * sp + w) * 4) > src_bytes) return DH_E_INVAL;
	for (uint32_t i = 0; i < n_rects; i++) {
		const dh_rect *q = &lr[i];
		if (q->w <= 0 || q->h <= 0 || q->x < 0 || q->y < 0 || (int64_t)q->x + q->w > w || (int64_t)q->y + q->h > h) return DH_E_INVAL;
	}
	int32_t st = dhw_lock_wait(r, DHW_LOCK_GUEST, wt);
	if (st != DH_OK) return st;
	uint8_t *px = (uint8_t *)r + DHW_OFF_PIXELS;
	uint32_t ds = dhw_stride(max_w), ss = sp * 4;
	uint32_t cw = DHW_LOAD(&r->w), ch = DHW_LOAD(&r->h), cs = DHW_LOAD(&r->scale_pct);
	uint32_t bx0 = DHW_LOAD(&r->x0), by0 = DHW_LOAD(&r->y0), bx1 = DHW_LOAD(&r->x1), by1 = DHW_LOAD(&r->y1);
	int full = n_rects == 0 || cw != w || ch != h || cs != dd.scale_pct || cw == 0;
	uint32_t x0 = 0, y0 = 0, x1 = w, y1 = h;
	if (full) dhw_copy_rect(px, ds, (const uint8_t *)src, ss, 0, 0, w, h);
	else {
		x0 = w; y0 = h; x1 = 0; y1 = 0;
		for (uint32_t i = 0; i < n_rects; i++) {
			uint32_t qx = (uint32_t)lr[i].x, qy = (uint32_t)lr[i].y, qw = (uint32_t)lr[i].w, qh = (uint32_t)lr[i].h;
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
	DHW_STORE(&r->w, w); DHW_STORE(&r->h, h); DHW_STORE(&r->scale_pct, dd.scale_pct);
	DHW_STORE(&r->x0, x0); DHW_STORE(&r->y0, y0); DHW_STORE(&r->x1, x1); DHW_STORE(&r->y1, y1);
	if (notify) DHW_STORE(&r->notify, DHW_LOAD(&r->notify) | 1u);
	DHW_STORE(&r->present_count, DHW_LOAD(&r->present_count) + 1u);
	dhw_unlock(r, DHW_LOCK_GUEST);
	return DH_OK;
}

// Provider side: one try, never waits. Copies each field once, clears the box and notify, checks the copy against the provider's own
// limits and clips the box to the frame. DHW_BAD still consumes the box; out is then not to be used except for count. DHW_NONE: no present yet.
static inline int dhw_take(dhw_region *r, uint32_t max_w, uint32_t max_h, dhw_frame *out) {
	if (!dhw_lock_try(r, DHW_LOCK_PROVIDER)) return DHW_BUSY;
	dhw_frame f;
	f.w = DHW_LOAD(&r->w); f.h = DHW_LOAD(&r->h); f.scale_pct = DHW_LOAD(&r->scale_pct); f.count = DHW_LOAD(&r->present_count);
	f.x0 = DHW_LOAD(&r->x0); f.y0 = DHW_LOAD(&r->y0); f.x1 = DHW_LOAD(&r->x1); f.y1 = DHW_LOAD(&r->y1); f.notify = DHW_LOAD(&r->notify);
	DHW_STORE(&r->x0, 0); DHW_STORE(&r->y0, 0); DHW_STORE(&r->x1, 0); DHW_STORE(&r->y1, 0); DHW_STORE(&r->notify, 0);
	dhw_unlock(r, DHW_LOCK_PROVIDER);
	f.notify = f.notify != 0;
	if (!(f.w | f.h | f.count)) { *out = f; return DHW_NONE; }
	if (f.x1 > f.w) f.x1 = f.w;
	if (f.y1 > f.h) f.y1 = f.h;
	if (f.x0 >= f.x1 || f.y0 >= f.y1) f.x0 = f.y0 = f.x1 = f.y1 = 0;
	*out = f;
	return f.w < 1 || f.w > max_w || f.h < 1 || f.h > max_h || !dhw_scale_ok(f.scale_pct) ? DHW_BAD : DHW_TAKEN;
}

// Copies the frame out as BGRA rows of stride_px pixels, WITHOUT writing any word of the region: a reader that is neither the guest nor the
// provider (the program itself, an attached driver) must not own a lock word, because each word has ONE holder at a time. It is a sequence check:
// load lock_g with acquire, it must be 0; note w, h and present_count; copy the rows; acquire fence; lock_g must still be 0 and present_count
// unchanged; else look again after pause(), at most max_tries times, then DH_E_TIMEOUT. A result is only given from an attempt that passed the
// check, so a present in the middle of a copy gives a retry, never a mixed frame.
// Why it is enough, checked against dhw_publish line by line: the guest stores lock_g = 1, runs a seq_cst fence (dhw_lock_wait), and only
// then stores the pixels (dhw_copy_rect), then w, h, scale, the box, then present_count + 1 (every successful present adds one), then releases
// lock_g = 0. (1) A present that is running when the reader starts has stored lock_g = 1 before every pixel store; the reader's first load
// is acquire, and a 0 from it means the present's release store has been seen, so all its stores are seen, or it has not begun. (2) If the
// copy reads a pixel or a field that a present stored, that present's lock_g = 1 store precedes the store in the guest's order (the fence), and
// the reader's acquire fence orders its pixel loads before the final load of lock_g, so the final load sees 1, or the 0 of that present's
// release store; with that 0 the present_count store before it is seen too, and the count differs from the noted one. (3) A present that
// begins after the noted count is taken is case (2) if it reaches the reader's loads, and invisible if not. So "lock_g 0 before and after, count
// unchanged" means that no present stored anything that was read. The provider's word is not looked at: the provider only reads.
// The pixel reads race with a guest that presents meanwhile, by design; a ThreadSanitizer build does not instrument this function.
#if defined(__has_feature)
#if __has_feature(thread_sanitizer)
#define DHW_NO_TSAN __attribute__((no_sanitize("thread")))
#endif
#endif
#ifndef DHW_NO_TSAN
#define DHW_NO_TSAN
#endif
// dh_shared_out for the readback, not instrumented by ThreadSanitizer (its pixel reads race with a present by design, see above); the same
// aligned volatile loads. Without ThreadSanitizer it is dh_shared_out itself.
#if defined(__SANITIZE_THREAD__) || __has_feature(thread_sanitizer)
static inline void DHW_NO_TSAN dhw_shared_out_nt(void *priv, const void *shared, size_t n) {
	uint8_t *d = (uint8_t *)priv; const volatile uint8_t *s = (const volatile uint8_t *)shared;
	for (; n && ((uintptr_t)s & (DH_SHARED_WORD - 1)); n--) *d++ = *s++;
	for (; n >= DH_SHARED_WORD; n -= DH_SHARED_WORD, s += DH_SHARED_WORD, d += DH_SHARED_WORD) { size_t w = *(const volatile size_t *)s; __builtin_memcpy(d, &w, DH_SHARED_WORD); }
	for (; n; n--) *d++ = *s++;
}
#define DHW_SHARED_OUT dhw_shared_out_nt
#else
#define DHW_SHARED_OUT dh_shared_out
#endif
static inline int32_t DHW_NO_TSAN dhw_readback(const dhw_region *r, uint32_t max_w, uint32_t max_h, uint32_t order, uint32_t alpha, void *out,
                                               uint32_t out_bytes, uint32_t stride_px, uint32_t *w, uint32_t *h, uint32_t *count, const dhw_wait *wt) {
	for (uint32_t tries = 0;; tries++) {
		if (__atomic_load_n(&r->lock_g, __ATOMIC_ACQUIRE) == 0) {
			uint32_t fw = DHW_LOAD(&r->w), fh = DHW_LOAD(&r->h), fc = DHW_LOAD(&r->present_count);
			int32_t st = DH_OK;
			if (fw == 0 && fh == 0) st = DH_OK;
			else if (fw < 1 || fw > max_w || fh < 1 || fh > max_h) st = DH_E_FAULT;
			else if (stride_px < fw) st = DH_E_INVAL;
			else if ((((uint64_t)(fh - 1) * stride_px + fw) * 4) > out_bytes) st = DH_E_TOO_BIG;
			else {
				const uint8_t *px = (const uint8_t *)r + DHW_OFF_PIXELS;
				uint8_t row[DHW_MAX_DIM * 4]; // the region is read only through dh_shared_out, into this private row
				for (uint32_t j = 0; j < fh && st == DH_OK; j++) {
					DHW_SHARED_OUT(row, px + (size_t)j * dhw_stride(max_w), (size_t)fw * 4);
					if (!dhw_row_to_bgra((uint8_t *)out + (size_t)j * stride_px * 4, row, fw, order, alpha)) st = DH_E_INVAL;
				}
			}
			__atomic_thread_fence(__ATOMIC_ACQUIRE);
			if (__atomic_load_n(&r->lock_g, __ATOMIC_ACQUIRE) == 0 && DHW_LOAD(&r->present_count) == fc) {
				if (st == DH_OK || st == DH_E_TOO_BIG || st == DH_E_INVAL) { *w = fw; *h = fh; *count = fc; }
				return st;
			}
		}
		if (tries + 1 >= wt->max_tries) return DH_E_TIMEOUT;
		if (wt->pause) { int32_t st = wt->pause(tries, wt->ctx); if (st != DH_OK) return st; }
	}
}
#endif
