// SPDX-License-Identifier: GPL-3.0-only
// dh_draw: see dh_draw.h. Rules in short: every region field is read once under the lock and checked; a size change restarts the draw once;
// new surfaces are written page by page before the lock is taken; a surface is drawn into only when free.
#include "dh_draw.h"
#include <CoreFoundation/CoreFoundation.h>
#include <os/lock.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>

enum { S_FREE, S_DRAWING, S_MAIN, S_SCREEN, S_RETIRED }; // retired: a later surface is on screen, free once IOSurfaceIsInUse says no
#define SPIN_NS 2000000ull
typedef struct box { uint32_t x0, y0, x1, y1; } box;
typedef struct surf { IOSurfaceRef s; int state; uint32_t seq; box dmg; } surf;
struct dhd {
	dhd_cfg c;
	os_unfair_lock mu; // states and seq only, held for a few loads and stores
	surf sf[2];
	uint32_t sw, sh, fw, fh, seq; // surface size; size of the last frame taken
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
static uint64_t pair_bytes(uint32_t w, uint32_t h) { return 2ull * dhw_stride(w) * h; }

dhd *dhd_new(const dhd_cfg *c) {
	if (!c->r || !c->host.handover || !dhw_region_bytes(c->max_w, c->max_h)) return NULL;
	if ((c->order != DH_PIX_BGRA_LE && c->order != DH_PIX_ARGB_BE) || (c->alpha != DH_ALPHA_PREMUL && c->alpha != DH_ALPHA_OPAQUE_X)) return NULL;
	dhd *d = calloc(1, sizeof *d);
	if (d) { d->c = *c; d->mu = OS_UNFAIR_LOCK_INIT; d->spin_ok = 1; }
	return d;
}

static void drop_surfaces(dhd *d) {
	if (!d->sw) return;
	for (int i = 0; i < 2; i++) { CFRelease(d->sf[i].s); d->sf[i].s = NULL; }
	unreserve(d->c.lim_conn, pair_bytes(d->sw, d->sh)); unreserve(d->c.lim_prov, pair_bytes(d->sw, d->sh));
	d->sw = d->sh = 0;
}
void dhd_free(dhd *d) { if (d) { drop_surfaces(d); free(d); } }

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

// New pair at w x h, every page written once now, so that the slow first touch never happens while the guest waits for the lock.
static int resize(dhd *d, uint32_t w, uint32_t h) {
	drop_surfaces(d);
	uint64_t n = pair_bytes(w, h);
	if (!reserve(d->c.lim_conn, n)) return DHD_LIMIT;
	if (!reserve(d->c.lim_prov, n)) { unreserve(d->c.lim_conn, n); return DHD_LIMIT; }
	for (int i = 0; i < 2; i++) {
		IOSurfaceRef s = make_surface(w, h);
		if (!s || IOSurfaceLock(s, 0, NULL) != 0) {
			if (s) CFRelease(s);
			if (i) { CFRelease(d->sf[0].s); d->sf[0].s = NULL; }
			unreserve(d->c.lim_conn, n); unreserve(d->c.lim_prov, n);
			return DHD_ERR;
		}
		memset(IOSurfaceGetBaseAddress(s), 0, IOSurfaceGetAllocSize(s));
		IOSurfaceUnlock(s, 0, NULL);
		d->sf[i].s = s;
	}
	if (d->c.host.trace) d->c.host.trace(d->c.host.ctx, DHD_T_TOUCH);
	os_unfair_lock_lock(&d->mu);
	d->sw = w; d->sh = h;
	box full = { 0, 0, w, h };
	for (int i = 0; i < 2; i++) { d->sf[i].state = S_FREE; d->sf[i].dmg = full; }
	d->pend = full; // whatever was pending is now the whole frame
	os_unfair_lock_unlock(&d->mu);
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

// A surface is free, or retired with no user left. Called with mu held.
static int pick_free(dhd *d) {
	for (int i = 0; i < 2; i++)
		if (d->sf[i].state == S_RETIRED && !IOSurfaceIsInUse(d->sf[i].s)) d->sf[i].state = S_FREE;
	for (int i = 0; i < 2; i++) if (d->sf[i].state == S_FREE) { d->sf[i].state = S_DRAWING; return i; }
	return -1;
}

// Copies the box of surface k out of the region, which the caller holds, as BGRA.
static int copy_box(dhd *d, int k, const box *b) {
	IOSurfaceRef s = d->sf[k].s;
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
			int st = resize(d, w, h);
			if (st != DHD_DREW) { o->status = st; return st; }
			continue; // once more, at the new size; a second change is left to the retry
		}
		os_unfair_lock_lock(&d->mu);
		int k = pick_free(d);
		if (k >= 0) {
			box_clip(&d->pend, w, h);
			box_add(&d->sf[0].dmg, &d->pend); box_add(&d->sf[1].dmg, &d->pend);
			memset(&d->pend, 0, sizeof d->pend);
		}
		os_unfair_lock_unlock(&d->mu);
		if (k < 0) { dhw_unlock(r, DHW_LOCK_PROVIDER); o->status = DHD_LATER; o->retry_ms = 8; return o->status; }
		box dmg = d->sf[k].dmg;
		box_clip(&dmg, w, h);
		int ok = copy_box(d, k, &dmg);
		dhw_unlock(r, DHW_LOCK_PROVIDER);
		os_unfair_lock_lock(&d->mu);
		d->sf[k].dmg = (box){ 0, 0, 0, 0 };
		if (ok) { d->sf[k].state = S_MAIN; d->sf[k].seq = ++d->seq; }
		else { d->sf[k].state = S_FREE; d->sf[k].dmg = (box){ 0, 0, w, h }; } // the copy failed: what it should have written is unknown
		os_unfair_lock_unlock(&d->mu);
		if (!ok) { o->status = DHD_ERR; return o->status; }
		o->w = w; o->h = h; o->scale_pct = sc;
		if (d->c.want_crc) o->crc = dhd_surface_crc(d->sf[k].s, w, h);
		CFRetain(d->sf[k].s);
		d->c.host.handover(d->c.host.ctx, d->sf[k].s, w, h, sc);
		o->status = DHD_DREW; return o->status;
	}
	o->status = DHD_LATER; o->retry_ms = 8;
	return o->status;
}

void dhd_contents_set(dhd *d, IOSurfaceRef s) {
	os_unfair_lock_lock(&d->mu);
	for (int i = 0; i < 2; i++) {
		if (d->sf[i].s != s || d->sf[i].state != S_MAIN) continue;
		d->sf[i].state = S_SCREEN;
		surf *o = &d->sf[1 - i];
		if ((o->state == S_SCREEN || o->state == S_MAIN) && o->seq < d->sf[i].seq) o->state = S_RETIRED;
		break;
	}
	os_unfair_lock_unlock(&d->mu);
}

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
