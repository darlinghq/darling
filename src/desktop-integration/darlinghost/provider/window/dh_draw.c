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
	uint32_t later;               // LATER answers in a row, for the growing retry time
	int (*fail)(void *ctx);       // tests only
	int tf;                       // second-surface creations that failed in IOSurface in a row (not for memory); 3 or more: a retry creates only when due
	uint32_t tf_tries;            // retries armed since the failures began (the budget of TF_TRIES), reset by a present
	uint64_t tf_at;               // not before this time (now_ns) does a retry create once more
	int topup_st;                 // LIMIT: the current size has one surface and no second one fits, nothing of this window can free memory
	box pend;                     // damage taken from the region and not yet given to the surfaces
	int spin_ok;
};

#define TF_MAX 3          // failed creations of the second surface in a row after which a retry creates nothing and a window that cannot draw answers ERR
#define IDLE_RETRY_MS 16
#define TF_TRIES 6        // timed retries after the third failure: 1 s, 2 s, 4 s, ... after that only a present tries again
#define TF_FIRST_MS 1000
static uint64_t clock_now(dhd *d) { return d->c.host.now_ns ? d->c.host.now_ns(d->c.host.ctx) : 0; }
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
// Reserves need bytes using up to credit bytes already held by this window, returning any unused credit immediately.
static int reserve_with_credit(dhd *d, uint64_t need, uint64_t *credit) {
	if (*credit >= need) {
		if (*credit > need) unreserve2(d, *credit - need);
		*credit = 0;
		return 1;
	}
	if (!reserve2(d, need - *credit)) return 0;
	*credit = 0;
	return 1;
}

dhd *dhd_new(const dhd_cfg *c) {
	if (!c->r || !c->host.handover || !dhw_region_bytes(c->max_w, c->max_h)) return NULL;
	if ((c->order != DH_PIX_BGRA_LE && c->order != DH_PIX_ARGB_BE) || (c->alpha != DH_ALPHA_PREMUL && c->alpha != DH_ALPHA_OPAQUE_X)) return NULL;
	dhd *d = calloc(1, sizeof *d);
	if (d) { d->c = *c; d->mu = OS_UNFAIR_LOCK_INIT; d->spin_ok = 1; }
	return d;
}

// mu held: empties slot i and leaves the release of the surface to the caller (after mu is dropped).
// When keep_credit is non-NULL, its bytes are added there instead of unreserved, so resize() can transfer them to the new size.
static void empty_slot_ex(dhd *d, int i, IOSurfaceRef rel[NS], uint64_t *keep_credit) {
	rel[i] = d->sf[i].s;
	if (keep_credit) *keep_credit += d->sf[i].bytes;
	else unreserve2(d, d->sf[i].bytes);
	memset(&d->sf[i], 0, sizeof d->sf[i]);
}
static void empty_slot(dhd *d, int i, IOSurfaceRef rel[NS]) { empty_slot_ex(d, i, rel, NULL); }
static void release_all(dhd *d, IOSurfaceRef rel[NS]) {
	for (int i = 0; i < NS; i++) if (rel[i]) { if (d->c.host.trace) d->c.host.trace(d->c.host.ctx, DHD_T_RELEASE); CFRelease(rel[i]); }
}
// mu held. Surfaces nobody uses any more: retired and not in use by IOSurface. Those of the wanted size can be drawn into again, the others go.
static void reclaim_ex(dhd *d, uint32_t w, uint32_t h, IOSurfaceRef rel[NS], uint64_t *keep_credit) {
	for (int i = 0; i < NS; i++) {
		surf *s = &d->sf[i];
		if (s->state == S_RETIRED && !IOSurfaceIsInUse(s->s)) s->state = S_FREE;
		if (s->state == S_FREE && (s->w != w || s->h != h) && !IOSurfaceIsInUse(s->s)) empty_slot_ex(d, i, rel, keep_credit); // asked again: a surface freed earlier may be in use now
	}
}
static void reclaim(dhd *d, uint32_t w, uint32_t h, IOSurfaceRef rel[NS]) { reclaim_ex(d, w, h, rel, NULL); }
void dhd_free(dhd *d) {
	if (!d) return;
	IOSurfaceRef rel[NS] = { 0 };
	os_unfair_lock_lock(&d->mu);
	for (int i = 0; i < NS; i++) if (d->sf[i].s) empty_slot(d, i, rel);
	os_unfair_lock_unlock(&d->mu);
	release_all(d, rel); free(d);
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


// Makes the surfaces of size w x h that the window lacks (two in all; one when memory for two is not there and it has none), every page written
// once now, so that the slow first touch never happens while the guest waits for the lock. All the bytes are reserved first: a refusal creates
// nothing, so a retry costs a few atomic operations. Older surfaces stay (counted) while main or IOSurface may use them.
// DREW: at least one surface of this size exists. LATER: this window holds surfaces of another size that main may still let go, so memory can
// come back. LIMIT: it holds no such surface, so only other windows can free memory. ERR: IOSurface failed (nothing stays counted).
static int grow(dhd *d, uint32_t w, uint32_t h, uint64_t credit) {
	uint64_t each = (uint64_t)dhw_stride(w) * h;
	IOSurfaceRef ns[2] = { 0, 0 }; int slot[2], free_slots = 0, live = 0, have = 0, n, st = DHD_DREW;
	os_unfair_lock_lock(&d->mu);
	for (int i = 0; i < NS; i++) { if (d->sf[i].s) { live++; have += d->sf[i].w == w && d->sf[i].h == h; } else if (free_slots < 2) slot[free_slots++] = i; }
	os_unfair_lock_unlock(&d->mu);
	n = have >= 2 ? 0 : 2 - have;
	if (n > free_slots) n = free_slots;
	d->topup_st = 0;
	if (!n) { if (credit) unreserve2(d, credit); return have ? DHD_DREW : DHD_LATER; }
	if (!reserve_with_credit(d, n * each, &credit)) {
		int why = live > have ? DHD_LATER : DHD_LIMIT; // something of another size may still be let go, or only other windows can free memory
		if (n == 2 && !have && live && reserve_with_credit(d, each, &credit)) { n = 1; d->topup_st = why; } // an older surface is still on screen and keeps bytes: one surface first, the second when that one is set and the old one let go
		else { if (credit) unreserve2(d, credit); d->topup_st = have ? why : 0; return have ? DHD_DREW : why; }
	}
	for (int i = 0; i < n && st == DHD_DREW; i++) {
		if (d->c.host.trace) d->c.host.trace(d->c.host.ctx, DHD_T_CREATE);
		ns[i] = d->fail && d->fail(d->c.host.ctx) ? NULL : make_surface(w, h);
		if (!ns[i] || IOSurfaceLock(ns[i], 0, NULL) != 0) { st = DHD_ERR; if (ns[i]) { CFRelease(ns[i]); ns[i] = NULL; } break; }
		memset(IOSurfaceGetBaseAddress(ns[i]), 0, IOSurfaceGetAllocSize(ns[i]));
		IOSurfaceUnlock(ns[i], 0, NULL);
	}
	if (st != DHD_DREW) { // whatever was made is given back, with every byte reserved for it
		for (int i = 0; i < n; i++) if (ns[i]) CFRelease(ns[i]);
		unreserve2(d, n * each);
		return st;
	}
	os_unfair_lock_lock(&d->mu);
	for (int i = 0; i < n; i++) d->sf[slot[i]] = (surf){ ns[i], S_FREE, 0, w, h, each, { 0, 0, w, h } };
	os_unfair_lock_unlock(&d->mu);
	if (have + n >= 2) d->topup_st = 0;
	return DHD_DREW;
}

static uint64_t ms_until(uint64_t now, uint64_t t) { return (t - now + 999999ull) / 1000000ull; }
static uint32_t later_ms(dhd *d) { uint32_t s = d->later < 3 ? d->later : 3; d->later++; return 8u << s; } // 8, 16, 32, 64

// A new size. The size and the surfaces change together: there is no current size until a surface of the new one exists, so a failure
// here never leaves a size whose surfaces are gone.
static int resize(dhd *d, uint32_t w, uint32_t h, dhd_result *o) {
	uint64_t now = d->c.host.now_ns ? d->c.host.now_ns(d->c.host.ctx) : 0;
	if (d->streak >= 2 && now && now < d->next_resize) { o->retry_ms = (uint32_t)ms_until(now, d->next_resize); return DHD_LATER; }
	IOSurfaceRef rel[NS] = { 0 };
	uint64_t credit = 0;
	os_unfair_lock_lock(&d->mu);
	d->sw = d->sh = 0; d->tf = d->tf_tries = 0;
	reclaim_ex(d, w, h, rel, &credit);
	os_unfair_lock_unlock(&d->mu);
	release_all(d, rel);
	int st = grow(d, w, h, credit);
	if (st == DHD_LATER) o->retry_ms = later_ms(d);
	if (st != DHD_DREW) return st;
	box full = { 0, 0, w, h };
	os_unfair_lock_lock(&d->mu);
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
		if (d->sf[i].state == S_FREE && d->sf[i].w == d->sw && d->sf[i].h == d->sh && !IOSurfaceIsInUse(d->sf[i].s)) { d->sf[i].state = S_DRAWING; return i; } // asked at the moment of choice: an idle call may have freed it before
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
	if (box_empty(&d->pend)) { // nothing to draw: let go of retired surfaces that nobody uses any more, so an idle window holds no old bytes
		IOSurfaceRef rel[NS] = { 0 }; int left = 0;
		os_unfair_lock_lock(&d->mu);
		reclaim(d, d->sw, d->sh, rel);
		for (int i = 0; i < NS; i++) left += d->sf[i].state == S_RETIRED || (d->sf[i].state == S_FREE && (d->sf[i].w != d->sw || d->sf[i].h != d->sh)); // still held: in use, of the old size too
		os_unfair_lock_unlock(&d->mu);
		release_all(d, rel);
		o->status = DHD_IDLE; o->retry_ms = left ? IDLE_RETRY_MS : 0; return DHD_IDLE;
	}
	uint64_t now = d->tf >= TF_MAX ? clock_now(d) : 0; // the clock is read only while failures are being waited out
	if (d->sw && (f || d->tf < TF_MAX || (d->tf_tries <= TF_TRIES && now >= d->tf_at))) { // a window that started on one surface gets its second as soon as memory allows
		if (f) d->tf_tries = 0; // a present gets the whole budget again
		if (grow(d, d->sw, d->sh, 0) == DHD_ERR) {
			if (++d->tf >= TF_MAX) { now = clock_now(d); d->tf_at = now + ((uint64_t)TF_FIRST_MS << d->tf_tries++) * 1000000ull; }
		} else d->tf = 0;
	}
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
		release_all(d, rel);
		if (k < 0) {
			dhw_unlock(r, DHW_LOCK_PROVIDER);
			if (d->topup_st == DHD_LIMIT) { o->status = DHD_LIMIT; return o->status; } // one surface and no room for a second: it can never be redrawn
			if (d->tf >= TF_MAX) { // the second surface keeps failing in IOSurface: the caller tries again after a while, a few times
				o->status = DHD_ERR; o->retry_ms = d->tf_tries <= TF_TRIES && now && now < d->tf_at ? (uint32_t)ms_until(now, d->tf_at) : 0; return o->status;
			} // the second surface keeps failing in IOSurface and nothing can be drawn: the next present tries again
			o->status = DHD_LATER; o->retry_ms = later_ms(d); return o->status;
		}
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
		d->later = 0;
		o->w = w; o->h = h; o->scale_pct = sc;
		if (d->c.want_crc) o->crc = dhd_surface_crc(sk, w, h);
		CFRetain(sk);
		d->c.host.handover(d->c.host.ctx, sk, w, h, sc);
		o->status = DHD_DREW; return o->status;
	}
	o->status = DHD_LATER; o->retry_ms = 8;
	return o->status;
}

void dhd_test_fail(dhd *d, int (*fail)(void *ctx)) { d->fail = fail; }
int dhd_mu_held(dhd *d) { if (!os_unfair_lock_trylock(&d->mu)) return 1; os_unfair_lock_unlock(&d->mu); return 0; }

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
