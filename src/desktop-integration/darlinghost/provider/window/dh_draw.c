// SPDX-License-Identifier: GPL-3.0-only
// dh_draw: see dh_draw.h. Rules in short: every region field is read once under the lock and checked; a size change restarts the draw once;
// new surfaces are written page by page before the lock is taken; a surface is drawn into only when free.
#include "dh_draw.h"
#include <CoreFoundation/CoreFoundation.h>
#include <os/lock.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>

// A surface object is counted from before its creation until nobody uses it. Live surfaces per window are limited to NS: the current pair,
// plus the pair of the previous size while main or the layer may still use it. A third size waits (LATER) until main lets one go.
enum { S_EMPTY, S_FREE, S_DRAWING, S_MAIN, S_SCREEN, S_RETIRED }; // retired: a later surface is on screen, free once IOSurfaceIsInUse says no
#define NS 4
#define SPIN_NS 2000000ull
typedef struct box { uint32_t x0, y0, x1, y1; } box;
typedef struct surf { IOSurfaceRef s; int state; uint32_t seq, w, h; uint64_t bytes; box dmg; } surf;
struct dhd {
	dhd_cfg c;
	os_unfair_lock mu; // covers every field of sf[] except dmg, and is never held across a callback or a copy; the draw queue is its only writer
	surf sf[NS];
	uint32_t sw, sh, fw, fh, seq; // size of the current pair; size of the last frame taken (draw queue only, as are the rest)
	uint32_t streak;              // resizes in a row without a draw at an unchanged size
	uint64_t next_resize;         // not before this time (now_ns), once the streak is 2 or more
	box pend;                     // damage taken from the region and not yet given to the surfaces
	int spin_ok;
};

static int box_empty(const box *b) { return b->x0 >= b->x1 || b->y0 >= b->y1; }
static void box_add(box *a, const box *b) {
	if (box_empty(b)) return;
	if (box_empty(a)) { *a = *b; return; }
	if (b->x0 < a->x0) a->x0 = b->x0;
	if (b->y0 < a->y0) a->y0 = b->y0;
	if (b->x1 > a->x1) a->x1 = b->x1;
	if (b->y1 > a->y1) a->y1 = b->y1;
}
static void box_clip(box *b, uint32_t w, uint32_t h) {
	if (b->x1 > w) b->x1 = w;
	if (b->y1 > h) b->y1 = h;
	if (box_empty(b)) memset(b, 0, sizeof *b);
}

static int reserve(dhd_limit *l, uint64_t n) {
	if (!l) return 1;
	uint64_t u = __atomic_load_n(&l->used, __ATOMIC_RELAXED);
	do { if (n > l->cap || u > l->cap - n) return 0; } while (!__atomic_compare_exchange_n(&l->used, &u, u + n, 1, __ATOMIC_RELAXED, __ATOMIC_RELAXED));
	return 1;
}
static void unreserve(dhd_limit *l, uint64_t n) { if (l) __atomic_fetch_sub(&l->used, n, __ATOMIC_RELAXED); }
static int reserve2(dhd *d, uint64_t n) {
	if (!reserve(d->c.lim_conn, n)) return 0;
	if (!reserve(d->c.lim_prov, n)) { unreserve(d->c.lim_conn, n); return 0; }
	return 1;
}
static void unreserve2(dhd *d, uint64_t n) { unreserve(d->c.lim_conn, n); unreserve(d->c.lim_prov, n); }

dhd *dhd_new(const dhd_cfg *c) {
	if (!c->r || !c->host.handover || !dhw_region_bytes(c->max_w, c->max_h)) return NULL;
	if ((c->order != DH_PIX_BGRA_LE && c->order != DH_PIX_ARGB_BE) || (c->alpha != DH_ALPHA_PREMUL && c->alpha != DH_ALPHA_OPAQUE_X)) return NULL;
	dhd *d = calloc(1, sizeof *d);
	if (d) { d->c = *c; d->mu = OS_UNFAIR_LOCK_INIT; d->spin_ok = 1; }
	return d;
}

// mu held: empties slot i, gives its bytes back, and leaves the release of the surface to the caller (after mu is dropped).
static void empty_slot(dhd *d, int i, IOSurfaceRef rel[NS]) {
	rel[i] = d->sf[i].s;
	unreserve2(d, d->sf[i].bytes);
	memset(&d->sf[i], 0, sizeof d->sf[i]);
}
static void release_all(IOSurfaceRef rel[NS]) { for (int i = 0; i < NS; i++) if (rel[i]) CFRelease(rel[i]); }
// mu held. Surfaces nobody uses any more: retired and not in use by IOSurface. Those of the wanted size can be drawn into again, the others go.
static void reclaim(dhd *d, uint32_t w, uint32_t h, IOSurfaceRef rel[NS]) {
	for (int i = 0; i < NS; i++) {
		surf *s = &d->sf[i];
		if (s->state == S_RETIRED && !IOSurfaceIsInUse(s->s)) s->state = S_FREE;
		if (s->state == S_FREE && (s->w != w || s->h != h)) empty_slot(d, i, rel);
	}
}
void dhd_free(dhd *d) {
	if (!d) return;
	IOSurfaceRef rel[NS] = { 0 };
	os_unfair_lock_lock(&d->mu);
	for (int i = 0; i < NS; i++) if (d->sf[i].s) empty_slot(d, i, rel);
	os_unfair_lock_unlock(&d->mu);
	release_all(rel); free(d);
}
uint32_t dhd_live(dhd *d) {
	uint32_t n = 0;
	os_unfair_lock_lock(&d->mu);
	for (int i = 0; i < NS; i++) n += d->sf[i].s != NULL;
	os_unfair_lock_unlock(&d->mu);
	return n;
}

static IOSurfaceRef make_surface(uint32_t w, uint32_t h) {
	int32_t iw = (int32_t)w, ih = (int32_t)h, bpe = 4, bpr = (int32_t)dhw_stride(w), fmt = 0x42475241; // 'BGRA'
	const void *k[5] = { kIOSurfaceWidth, kIOSurfaceHeight, kIOSurfaceBytesPerElement, kIOSurfaceBytesPerRow, kIOSurfacePixelFormat };
	int32_t *v[5] = { &iw, &ih, &bpe, &bpr, &fmt };
	CFNumberRef n[5]; CFDictionaryRef dict; IOSurfaceRef s = NULL;
	for (int i = 0; i < 5; i++) n[i] = CFNumberCreate(NULL, kCFNumberSInt32Type, v[i]);
	dict = CFDictionaryCreate(NULL, k, (const void **)n, 5, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	for (int i = 0; i < 5; i++) CFRelease(n[i]);
	if (dict) { s = IOSurfaceCreate(dict); CFRelease(dict); }
	if (s && IOSurfaceGetBytesPerRow(s) != (size_t)bpr) { CFRelease(s); s = NULL; } // the stride is counted against the limit
	return s;
}

static uint64_t ms_until(uint64_t now, uint64_t t) { return (t - now + 999999ull) / 1000000ull; }

// A new pair at w x h, every page written once now, so that the slow first touch never happens while the guest waits for the lock.
// The old surfaces stay (counted) as long as main or IOSurface may use them. DREW: the pair is ready; LATER: no room yet (o->retry_ms);
// LIMIT: it can never fit; ERR: IOSurface failed.
static int resize(dhd *d, uint32_t w, uint32_t h, dhd_result *o) {
	uint64_t each = (uint64_t)dhw_stride(w) * h, now = d->c.host.now_ns ? d->c.host.now_ns(d->c.host.ctx) : 0;
	if (d->streak >= 2 && now && now < d->next_resize) { o->retry_ms = (uint32_t)ms_until(now, d->next_resize); return DHD_LATER; }
	IOSurfaceRef rel[NS] = { 0 }, ns[2] = { 0, 0 }; int slot[2], n = 0, live = 0, have = 0, st = DHD_DREW;
	os_unfair_lock_lock(&d->mu);
	reclaim(d, w, h, rel);
	for (int i = 0; i < NS; i++) { if (d->sf[i].s) { live++; have += d->sf[i].w == w && d->sf[i].h == h; } else if (n < 2) slot[n++] = i; }
	os_unfair_lock_unlock(&d->mu);
	release_all(rel);
	int need = have >= 2 ? 0 : 2 - have; // surfaces of this size that still exist (an earlier size coming back) are used again
	if (n < need) { o->retry_ms = 8; return DHD_LATER; }
	for (int i = 0; i < need && st == DHD_DREW; i++) {
		if (!reserve2(d, each)) { st = live > have ? DHD_LATER : DHD_LIMIT; o->retry_ms = 8; break; }
		if (d->c.host.trace) d->c.host.trace(d->c.host.ctx, DHD_T_CREATE);
		ns[i] = make_surface(w, h);
		if (!ns[i] || IOSurfaceLock(ns[i], 0, NULL) != 0) { unreserve2(d, each); st = DHD_ERR; if (ns[i]) { CFRelease(ns[i]); ns[i] = NULL; } break; }
		memset(IOSurfaceGetBaseAddress(ns[i]), 0, IOSurfaceGetAllocSize(ns[i]));
		IOSurfaceUnlock(ns[i], 0, NULL);
	}
	if (st != DHD_DREW) { // whatever was made is given back
		for (int i = 0; i < need; i++) if (ns[i]) { CFRelease(ns[i]); unreserve2(d, each); }
		return st;
	}
	os_unfair_lock_lock(&d->mu);
	box full = { 0, 0, w, h };
	for (int i = 0; i < need; i++) d->sf[slot[i]] = (surf){ ns[i], S_FREE, 0, w, h, each, full };
	d->sw = w; d->sh = h;
	os_unfair_lock_unlock(&d->mu);
	d->pend = full; // whatever was pending is now the whole frame, for the surfaces that come back as well as the new ones
	if (++d->streak >= 2 && now) d->next_resize = now + (uint64_t)(8u << (d->streak - 2 > 2 ? 2 : d->streak - 2)) * 1000000ull;
	if (d->c.host.trace) d->c.host.trace(d->c.host.ctx, DHD_T_TOUCH);
	return DHD_DREW;
}

static int lock_region(dhd *d) {
	dhw_region *r = d->c.r;
	if (dhw_lock_try(r, DHW_LOCK_PROVIDER)) d->spin_ok = 1;
	else {
		int got = 0;
		if (d->spin_ok && d->c.host.now_ns) { // one spin per failure streak: a guest that holds the lock costs the queue 2 ms, not 2 ms per try
			uint64_t t0 = d->c.host.now_ns(d->c.host.ctx);
			do { if (dhw_lock_try(r, DHW_LOCK_PROVIDER)) { got = 1; break; } } while (d->c.host.now_ns(d->c.host.ctx) - t0 < SPIN_NS);
		}
		d->spin_ok = got;
		if (!got) return 0;
	}
	if (d->c.host.trace) d->c.host.trace(d->c.host.ctx, DHD_T_LOCKED);
	return 1;
}

// mu held: a free surface of the current size, now being drawn into.
static int pick_free(dhd *d) {
	for (int i = 0; i < NS; i++)
		if (d->sf[i].state == S_FREE && d->sf[i].w == d->sw && d->sf[i].h == d->sh) { d->sf[i].state = S_DRAWING; return i; }
	return -1;
}

// Copies the box out of the region, which the caller holds, into surface s as BGRA.
static int copy_box(dhd *d, IOSurfaceRef s, const box *b) {
	if (box_empty(b)) return 1;
	if (IOSurfaceLock(s, 0, NULL) != 0) return 0;
	uint8_t *dst = IOSurfaceGetBaseAddress(s);
	size_t ds = IOSurfaceGetBytesPerRow(s);
	const uint8_t *src = (const uint8_t *)d->c.r + DHW_OFF_PIXELS;
	uint32_t ss = dhw_stride(d->c.max_w);
	uint8_t row[DHW_MAX_DIM * 4]; // the region is read only through dh_shared_out, into this private row
	for (uint32_t j = b->y0; j < b->y1; j++) {
		dh_shared_out(row, src + (size_t)j * ss + (size_t)b->x0 * 4, (size_t)(b->x1 - b->x0) * 4);
		dhw_row_to_bgra(dst + j * ds + (size_t)b->x0 * 4, row, b->x1 - b->x0, d->c.order, d->c.alpha);
	}
	IOSurfaceUnlock(s, 0, NULL);
	return 1;
}

int dhd_draw(dhd *d, const dhw_frame *f, dhd_result *o) {
	dhw_region *r = d->c.r;
	int resized = 0;
	memset(o, 0, sizeof *o);
	if (f) {
		box b = { f->x0, f->y0, f->x1, f->y1 };
		if (f->w != d->fw || f->h != d->fh) { box full = { 0, 0, f->w, f->h }; b = full; }
		d->fw = f->w; d->fh = f->h;
		box_clip(&b, f->w, f->h);
		box_add(&d->pend, &b);
	}
	if (box_empty(&d->pend)) { o->status = DHD_IDLE; return DHD_IDLE; }
	for (int attempt = 0; attempt < 2; attempt++) {
		if (!lock_region(d)) { o->status = DHD_BUSY; o->retry_ms = 1; return o->status; }
		uint32_t w = DHW_LOAD(&r->w), h = DHW_LOAD(&r->h), sc = DHW_LOAD(&r->scale_pct); // each once; everything below uses these
		if (d->c.host.trace) d->c.host.trace(d->c.host.ctx, DHD_T_READ);
		if (w < 1 || w > d->c.max_w || h < 1 || h > d->c.max_h || !dhw_scale_ok(sc)) {
			dhw_unlock(r, DHW_LOCK_PROVIDER);
			memset(&d->pend, 0, sizeof d->pend);
			o->status = DHD_BAD; return o->status;
		}
		if (w != d->sw || h != d->sh) {
			dhw_unlock(r, DHW_LOCK_PROVIDER);
			int st = resize(d, w, h, o);
			if (st != DHD_DREW) { o->status = st; return st; }
			resized = 1;
			continue; // once more, at the new size; a second change is left to the retry
		}
		IOSurfaceRef rel[NS] = { 0 }, sk = NULL;
		box dmg = { 0, 0, 0, 0 };
		os_unfair_lock_lock(&d->mu);
		reclaim(d, w, h, rel);
		int k = pick_free(d);
		if (k >= 0) {
			box_clip(&d->pend, w, h);
			for (int i = 0; i < NS; i++) if (d->sf[i].s && d->sf[i].w == w && d->sf[i].h == h) box_add(&d->sf[i].dmg, &d->pend);
			memset(&d->pend, 0, sizeof d->pend);
			sk = d->sf[k].s; dmg = d->sf[k].dmg;
		}
		os_unfair_lock_unlock(&d->mu);
		release_all(rel);
		if (k < 0) { dhw_unlock(r, DHW_LOCK_PROVIDER); o->status = DHD_LATER; o->retry_ms = 8; return o->status; }
		box_clip(&dmg, w, h);
		int ok = copy_box(d, sk, &dmg);
		dhw_unlock(r, DHW_LOCK_PROVIDER);
		os_unfair_lock_lock(&d->mu);
		d->sf[k].dmg = (box){ 0, 0, 0, 0 };
		if (ok) { d->sf[k].state = S_MAIN; d->sf[k].seq = ++d->seq; }
		else { d->sf[k].state = S_FREE; d->sf[k].dmg = (box){ 0, 0, w, h }; } // the copy failed: what it should have written is unknown
		os_unfair_lock_unlock(&d->mu);
		if (!ok) { o->status = DHD_ERR; return o->status; }
		if (!resized) d->streak = 0;
		o->w = w; o->h = h; o->scale_pct = sc;
		if (d->c.want_crc) o->crc = dhd_surface_crc(sk, w, h);
		CFRetain(sk);
		d->c.host.handover(d->c.host.ctx, sk, w, h, sc);
		o->status = DHD_DREW; return o->status;
	}
	o->status = DHD_LATER; o->retry_ms = 8;
	return o->status;
}

// A surface that main sets is on screen; every older one that was handed over or on screen is retired, whether main applied it or skipped it.
void dhd_contents_set(dhd *d, IOSurfaceRef s) {
	os_unfair_lock_lock(&d->mu);
	for (int i = 0; i < NS; i++) {
		if (d->sf[i].s != s || d->sf[i].state != S_MAIN) continue;
		d->sf[i].state = S_SCREEN;
		for (int j = 0; j < NS; j++)
			if (j != i && (d->sf[j].state == S_SCREEN || d->sf[j].state == S_MAIN) && d->sf[j].seq < d->sf[i].seq) d->sf[j].state = S_RETIRED;
		break;
	}
	os_unfair_lock_unlock(&d->mu);
}

IOSurfaceRef dhd_peek(dhd *d, uint32_t i) { return i < NS ? d->sf[i].s : NULL; }

static uint32_t crc_tab[256];
static void crc_init(void) {
	for (uint32_t i = 0; i < 256; i++) { uint32_t c = i; for (int k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1; crc_tab[i] = c; }
}
uint32_t dhd_surface_crc(IOSurfaceRef s, uint32_t w, uint32_t h) {
	static pthread_once_t once = PTHREAD_ONCE_INIT;
	pthread_once(&once, crc_init);
	if (IOSurfaceLock(s, kIOSurfaceLockReadOnly, NULL) != 0) return 0;
	const uint8_t *p = IOSurfaceGetBaseAddress(s);
	size_t stride = IOSurfaceGetBytesPerRow(s);
	uint32_t c = 0xFFFFFFFFu;
	for (uint32_t j = 0; j < h; j++) for (size_t i = 0; i < (size_t)w * 4; i++) c = crc_tab[(c ^ p[j * stride + i]) & 0xFF] ^ (c >> 8);
	IOSurfaceUnlock(s, kIOSurfaceLockReadOnly, NULL);
	return ~c;
}
