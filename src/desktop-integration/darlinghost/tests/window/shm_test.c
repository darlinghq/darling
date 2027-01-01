// SPDX-License-Identifier: GPL-3.0-only
// Unit tests of dh_window_shm.h on plain memory: layout, publish, take, readback and the lock. Prints "ok   case" or "FAIL case", exits 1 on any FAIL.
#include <pthread.h>
#include <sched.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

static uint32_t t_load(const uint32_t *p);
static void t_copy(void *d, const void *s, size_t n);
#define DHW_LOAD(p) t_load(p)
#define DHW_COPY(d, s, n) t_copy((d), (s), (n))
#include "dh_window_shm.h"

static int fails;
enum { A_ = 0xFFFFFFFFu };
#define CHECK(name, cond) do { if (cond) printf("ok   %s\n", name); else { printf("FAIL %s\n", name); fails++; } } while (0)

static dhw_region *probe_region; // set: a copy that finds the lock free breaks the rule that a present holds it
static int lock_free_in_copy;
static uint32_t *poke_addr, poke_val; static int poke_skip; // written once, right after the first state load (after poke_skip more loads)
static uint32_t reads[64]; static int counting;

static uint32_t t_load(const uint32_t *p) {
	uint32_t v = __atomic_load_n(p, __ATOMIC_RELAXED);
	if (counting && probe_region) { ptrdiff_t o = (const uint8_t *)p - (const uint8_t *)probe_region; if (o >= 0 && o < 256) reads[o / 4]++; }
	if (poke_addr && poke_skip-- <= 0) { __atomic_store_n(poke_addr, poke_val, __ATOMIC_RELAXED); poke_addr = 0; }
	return v;
}
static uint8_t *cp_lo, *cp_hi; static int cp_oob;
static void t_copy(void *d, const void *s, size_t n) {
	if (cp_hi && ((uint8_t *)d < cp_lo || (uint8_t *)d + n > cp_hi)) { cp_oob = 1; return; }
	if (probe_region && dhw_lock_try(probe_region, DHW_LOCK_PROVIDER)) { lock_free_in_copy = 1; dhw_unlock(probe_region, DHW_LOCK_PROVIDER); }
	DHW_COPY_DEFAULT(d, s, n);
}
static int32_t pause_yield(uint32_t i, void *ctx) { (void)i; (void)ctx; sched_yield(); return 0; }
static uint32_t pauses;
static int32_t pause_count(uint32_t i, void *ctx) { (void)i; (void)ctx; pauses++; return 0; }
static int32_t pause_gone(uint32_t i, void *ctx) { (void)ctx; pauses++; return i == 2 ? DH_E_PROVIDER_GONE : 0; }
static const dhw_wait W = { 100000, pause_yield, 0 };
static const dhw_wait W_SHORT = { 5, pause_count, 0 }, W_GONE = { 100000, pause_gone, 0 };

static dhw_region *mk(uint32_t mw, uint32_t mh) { void *p = mmap(0, dhw_region_bytes(mw, mh), PROT_READ | PROT_WRITE, MAP_ANON | MAP_PRIVATE, -1, 0); return p == MAP_FAILED ? 0 : p; }
static uint32_t *img(uint32_t w, uint32_t h, uint32_t c) { uint32_t *p = malloc((size_t)w * h * 4); for (size_t i = 0; i < (size_t)w * h; i++) p[i] = c; return p; }
static uint32_t px(dhw_region *r, uint32_t mw, uint32_t x, uint32_t y) { uint32_t v; memcpy(&v, (uint8_t *)r + DHW_OFF_PIXELS + (size_t)y * dhw_stride(mw) + (size_t)x * 4, 4); return v; }
static dh_present_desc D(uint32_t w, uint32_t h, uint32_t sp, uint32_t sc) { dh_present_desc d = { w, h, sp, sc, 0 }; return d; }
static int32_t pub(dhw_region *r, uint32_t mw, uint32_t mh, uint32_t w, uint32_t h, uint32_t sc, uint32_t c, const dh_rect *rc, uint32_t n, uint32_t notify) {
	uint32_t *s = img(w, h, c); dh_present_desc d = D(w, h, w, sc);
	int32_t st = dhw_publish(r, mw, mh, &d, s, w * h * 4, rc, n, notify, &W); free(s); return st;
}

static void test_layout(void) {
	CHECK("layout: 4096x4096 is 64 MiB + 16 KiB", dhw_region_bytes(4096, 4096) == (64u << 20) + DHW_OFF_PIXELS);
	CHECK("layout: 1x1", dhw_region_bytes(1, 1) == DHW_OFF_PIXELS + 64);
	CHECK("layout: 0, 4097 and 0 height refused", !dhw_region_bytes(0, 1) && !dhw_region_bytes(4097, 1) && !dhw_region_bytes(1, 0) && !dhw_region_bytes(1, 4097));
	CHECK("layout: stride is a multiple of 64 and holds max_w pixels", dhw_stride(1) == 64 && dhw_stride(16) == 64 && dhw_stride(17) == 128 && dhw_stride(4096) == 4096 * 4);
}

static void test_rects(void) {
	enum { MW = 64 };
	dhw_region *r = mk(MW, MW); dhw_frame f;
	CHECK("first present is a whole frame", pub(r, MW, MW, 64, 64, 100, 0xAA, (dh_rect[]){ { 0, 0, 1, 1 } }, 1, 0) == DH_OK && px(r, MW, 63, 63) == 0xAA && px(r, MW, 0, 0) == 0xAA);
	CHECK("take after a first present: whole damage", dhw_take(r, MW, MW, &f) == DHW_TAKEN && f.x0 == 0 && f.y0 == 0 && f.x1 == 64 && f.y1 == 64 && f.count == 1 && f.scale_pct == 100);
	dh_rect rc[16]; for (int i = 0; i < 16; i++) rc[i] = (dh_rect){ i * 3, 4 * (i % 4), 1 + i % 3, 2 };
	CHECK("16 rects accepted", pub(r, MW, MW, 64, 64, 100, 0xBB, rc, 16, 0) == DH_OK);
	int bad = 0;
	for (uint32_t y = 0; y < 64; y++) for (uint32_t x = 0; x < 64; x++) {
		int in = 0; for (int i = 0; i < 16; i++) in |= (int)x >= rc[i].x && (int)x < rc[i].x + rc[i].w && (int)y >= rc[i].y && (int)y < rc[i].y + rc[i].h;
		if (px(r, MW, x, y) != (in ? 0xBBu : 0xAAu)) bad++;
	}
	CHECK("16 rects: those pixels are new, all others unchanged", bad == 0);
	dhw_take(r, MW, MW, &f);
	CHECK("damage is the union of the rects", f.x0 == 0 && f.y0 == 0 && f.x1 == 46 && f.y1 == 14);
	CHECK("a new width alone copies the whole frame", pub(r, MW, MW, 48, 64, 100, 0xCC, (dh_rect[]){ { 5, 5, 1, 1 } }, 1, 0) == DH_OK && px(r, MW, 0, 0) == 0xCC && px(r, MW, 47, 63) == 0xCC);
	dhw_take(r, MW, MW, &f);
	CHECK("new width: damage is the whole frame", f.x1 == 48 && f.y1 == 64 && f.w == 48);
	CHECK("a new height alone copies the whole frame", pub(r, MW, MW, 48, 48, 100, 0xC1, (dh_rect[]){ { 5, 5, 1, 1 } }, 1, 0) == DH_OK && px(r, MW, 0, 0) == 0xC1 && px(r, MW, 47, 47) == 0xC1);
	dhw_take(r, MW, MW, &f);
	CHECK("new height: damage is the whole frame", f.x1 == 48 && f.y1 == 48 && f.h == 48);
	CHECK("a new scale copies the whole frame", pub(r, MW, MW, 48, 48, 200, 0xDD, (dh_rect[]){ { 5, 5, 1, 1 } }, 1, 0) == DH_OK && px(r, MW, 0, 0) == 0xDD && px(r, MW, 47, 47) == 0xDD);
	dhw_take(r, MW, MW, &f);
	CHECK("new scale: whole damage and the scale", f.x1 == 48 && f.y1 == 48 && f.scale_pct == 200);
	pub(r, MW, MW, 48, 48, 200, 0xEE, (dh_rect[]){ { 1, 1, 2, 2 } }, 1, 1);
	pub(r, MW, MW, 48, 48, 200, 0xEE, (dh_rect[]){ { 10, 10, 2, 2 } }, 1, 0);
	dhw_take(r, MW, MW, &f);
	CHECK("merged presents: union of the boxes, one notify, count 2 apart", f.x0 == 1 && f.y0 == 1 && f.x1 == 12 && f.y1 == 12 && f.notify == 1);
	dhw_take(r, MW, MW, &f);
	CHECK("a second take finds no damage and no notify", f.x1 == 0 && f.y1 == 0 && f.notify == 0);
	uint32_t c = r->present_count;
	CHECK("n_rects 0 with NULL rects is a whole frame", pub(r, MW, MW, 48, 48, 200, 0xFF, 0, 0, 0) == DH_OK && px(r, MW, 30, 30) == 0xFF && r->present_count == c + 1);
	r->present_count = 0xFFFFFFFFu; pub(r, MW, MW, 48, 48, 200, 1, 0, 0, 0);
	CHECK("the count wraps at 2^32", r->present_count == 0);
	dhw_take(r, MW, MW, &f);
	struct { const char *name; uint32_t x0, y0, x1, y1; } gb[] = { { "x1 past the frame", 1, 1, 99, 5 }, { "x0 >= x1", 7, 1, 3, 5 }, { "y1 past the frame", 1, 1, 5, 0xFFFFFFFFu }, { "all words set", A_, A_, A_, A_ } };
	for (unsigned i = 0; i < 4; i++) {
		r->x0 = gb[i].x0; r->y0 = gb[i].y0; r->x1 = gb[i].x1; r->y1 = gb[i].y1; pub(r, MW, MW, 48, 48, 200, 2, (dh_rect[]){ { 1, 1, 1, 1 } }, 1, 0);
		dhw_take(r, MW, MW, &f); char nm[80]; snprintf(nm, sizeof nm, "a pending box that is garbage (%s) means the whole frame", gb[i].name);
		CHECK(nm, f.x0 == 0 && f.y0 == 0 && f.x1 == 48 && f.y1 == 48);
	}
	munmap(r, dhw_region_bytes(MW, MW));
}

static void test_hostile_present(void) {
	enum { MW = 32 };
	dhw_region *r = mk(MW, MW); pub(r, MW, MW, 32, 32, 100, 7, 0, 0, 0);
	uint32_t cnt = r->present_count, *s = img(32, 32, 9);
	struct { const char *name; dh_present_desc d; uint32_t bytes; dh_rect rc; uint32_t n; int32_t want; } t[] = {
		{ "w 0", D(0, 8, 8, 100), 4096, { 0, 0, 1, 1 }, 1, DH_E_INVAL },
		{ "h 0", D(8, 0, 8, 100), 4096, { 0, 0, 1, 1 }, 1, DH_E_INVAL },
		{ "w above max", D(33, 8, 33, 100), 4096, { 0, 0, 1, 1 }, 1, DH_E_INVAL },
		{ "h above max", D(8, 33, 8, 100), 4096, { 0, 0, 1, 1 }, 1, DH_E_INVAL },
		{ "stride below w", D(8, 8, 7, 100), 4096, { 0, 0, 1, 1 }, 1, DH_E_INVAL },
		{ "stride 2^32-1 (64-bit size)", D(8, 2, 0xFFFFFFFFu, 100), 4096, { 0, 0, 1, 1 }, 1, DH_E_INVAL },
		{ "buffer one byte short", D(8, 8, 8, 100), 8 * 8 * 4 - 1, { 0, 0, 1, 1 }, 1, DH_E_INVAL },
		{ "scale 49", D(8, 8, 8, 49), 4096, { 0, 0, 1, 1 }, 1, DH_E_INVAL },
		{ "scale 401", D(8, 8, 8, 401), 4096, { 0, 0, 1, 1 }, 1, DH_E_INVAL },
		{ "rect width 0", D(8, 8, 8, 100), 4096, { 0, 0, 0, 1 }, 1, DH_E_INVAL },
		{ "rect height negative", D(8, 8, 8, 100), 4096, { 0, 0, 1, -1 }, 1, DH_E_INVAL },
		{ "rect x negative", D(8, 8, 8, 100), 4096, { -1, 0, 1, 1 }, 1, DH_E_INVAL },
		{ "rect x + w past the frame", D(8, 8, 8, 100), 4096, { 7, 0, 2, 1 }, 1, DH_E_INVAL },
		{ "rect x + w overflows int32", D(8, 8, 8, 100), 4096, { 0x7FFFFFFF, 0, 0x7FFFFFFF, 1 }, 1, DH_E_INVAL },
		{ "rect y + h overflows int32", D(8, 8, 8, 100), 4096, { 0, 0x7FFFFFFF, 1, 0x7FFFFFFF }, 1, DH_E_INVAL },
		{ "rect y + h past the frame", D(8, 8, 8, 100), 4096, { 0, 7, 1, 2 }, 1, DH_E_INVAL },
		{ "17 rects", D(8, 8, 8, 100), 4096, { 0, 0, 1, 1 }, 17, DH_E_LIMIT },
	};
	for (unsigned i = 0; i < sizeof t / sizeof t[0]; i++) {
		dh_rect rcs[17]; for (int k = 0; k < 17; k++) rcs[k] = t[i].rc;
		int32_t st = dhw_publish(r, MW, MW, &t[i].d, s, t[i].bytes < 4096 ? t[i].bytes : 4096, rcs, t[i].n, 0, &W);
		char nm[96]; snprintf(nm, sizeof nm, "hostile present: %s refused, nothing presented", t[i].name);
		CHECK(nm, st == t[i].want && r->present_count == cnt && px(r, MW, 0, 0) == 7 && ((r->lock_g | r->lock_p) == 0));
	}
	dh_present_desc d = D(8, 8, 8, 100);
	CHECK("NULL rects with n > 0 is DH_E_INVAL, before the limit", dhw_publish(r, MW, MW, &d, s, 256, 0, 17, 0, &W) == DH_E_INVAL);
	free(s); munmap(r, dhw_region_bytes(MW, MW));
}

static dh_rect late_rect = { 0, 0, 1, 1 };
static dh_present_desc *late_d;
static int32_t pause_late(uint32_t i, void *ctx) { (void)i; late_rect.y = 100000; late_rect.h = 100000; late_d->w = 7; late_d->h = 7; late_d->scale_pct = 300; __atomic_store_n(&((dhw_region *)ctx)->lock_p, 0, __ATOMIC_RELEASE); return 0; }
static void test_late_change(void) { // a caller thread changes a rect while the present waits for the lock
	enum { MW = 64 };
	dhw_region *r = mk(MW, MW); dhw_frame f; pub(r, MW, MW, 64, 64, 100, 7, 0, 0, 0); dhw_take(r, MW, MW, &f);
	uint8_t *src = calloc(64 * 64, 4); dh_present_desc d = D(64, 64, 64, 100); dhw_wait w = { 9, pause_late, r }; late_d = &d;
	cp_lo = (uint8_t *)r; cp_hi = cp_lo + dhw_region_bytes(MW, MW); cp_oob = 0; r->lock_p = 1;
	int32_t st = dhw_publish(r, MW, MW, &d, src, 64 * 64 * 4, &late_rect, 1, 0, &w);
	cp_hi = 0;
	CHECK("a rect changed while waiting for the lock: the copy stays inside the region", st == DH_OK && !cp_oob && r->y1 == 1);
	CHECK("a descriptor changed while waiting for the lock: size and scale are the ones that were checked", r->w == 64 && r->h == 64 && r->scale_pct == 100);
	free(src); munmap(r, dhw_region_bytes(MW, MW));
}

static void test_guard_page(void) {
	long pg = sysconf(_SC_PAGESIZE);
	for (int big = 0; big < 2; big++) {
		uint32_t m = big ? 4096 : 1, w = m;
		size_t bytes = (size_t)w * w * 4, map = ((bytes + pg - 1) / pg + 1) * pg;
		uint8_t *b = mmap(0, map, PROT_READ | PROT_WRITE, MAP_ANON | MAP_PRIVATE, -1, 0);
		mprotect(b + map - pg, pg, PROT_NONE);
		uint8_t *src = b + map - pg - bytes; memset(src, 0x5A, bytes); memcpy(src + bytes - 4, "\x01\x02\x03\x04", 4);
		dhw_region *r = mk(m, m); dh_present_desc d = D(w, w, w, 100); dh_rect rc = { (int32_t)w - 1, (int32_t)w - 1, 1, 1 };
		int32_t st = dhw_publish(r, m, m, &d, src, bytes, &rc, 1, 0, &W);
		CHECK(big ? "4096x4096: a buffer ending at a guard page, last pixel arrives" : "1x1: a buffer ending at a guard page, last pixel arrives", st == DH_OK && px(r, m, w - 1, w - 1) == 0x04030201u);
		munmap(r, dhw_region_bytes(m, m)); munmap(b, map);
	}
}

static void test_none_and_wait(void) {
	enum { MW = 16 };
	dhw_region *r = mk(MW, MW); dhw_frame f; uint32_t *s = img(8, 8, 1); dh_present_desc d = D(8, 8, 8, 100);
	CHECK("take before the first present: nothing yet, not a bad frame", dhw_take(r, MW, MW, &f) == DHW_NONE && ((r->lock_g | r->lock_p) == 0));
	pub(r, MW, MW, 8, 8, 100, 1, 0, 0, 0);
	CHECK("take after a present is a frame", dhw_take(r, MW, MW, &f) == DHW_TAKEN);
	r->lock_p = 1; pauses = 0; // the provider holds its word
	CHECK("a pause that reports a dead provider ends the wait with its status", dhw_publish(r, MW, MW, &d, s, 256, 0, 0, 0, &W_GONE) == DH_E_PROVIDER_GONE && pauses == 3);
	free(s); munmap(r, dhw_region_bytes(MW, MW));
}

static void test_take(void) {
	enum { MW = 16 };
	dhw_region *r = mk(MW, MW); dhw_frame f; dhw_lock_try(r, DHW_LOCK_GUEST);
	CHECK("take while the guest holds the lock: busy, and it does not wait, and it gives its own word back", dhw_take(r, MW, MW, &f) == DHW_BUSY && r->lock_g == 1 && r->lock_p == 0);
	dhw_unlock(r, DHW_LOCK_GUEST);
	struct { const char *name; uint32_t w, h, sc, x0, y0, x1, y1; int want; uint32_t bx0, by0, bx1, by1; } t[] = {
		{ "w 0", 0, 8, 100, 0, 0, 0, 0, DHW_BAD, 0, 0, 0, 0 },
		{ "h above max", 8, 17, 100, 0, 0, 0, 0, DHW_BAD, 0, 0, 0, 0 },
		{ "w 2^32-1", 0xFFFFFFFFu, 8, 100, 0, 0, 0, 0, DHW_BAD, 0, 0, 0, 0 },
		{ "scale 49", 8, 8, 49, 0, 0, 0, 0, DHW_BAD, 0, 0, 0, 0 },
		{ "scale 401", 8, 8, 401, 0, 0, 0, 0, DHW_BAD, 0, 0, 0, 0 },
		{ "box past the frame is clipped", 8, 8, 100, 2, 3, 99, 0xFFFFFFFFu, DHW_TAKEN, 2, 3, 8, 8 },
		{ "box with x0 >= x1 is empty", 8, 8, 100, 5, 1, 5, 4, DHW_TAKEN, 0, 0, 0, 0 },
		{ "box wholly outside is empty", 8, 8, 100, 20, 20, 30, 30, DHW_TAKEN, 0, 0, 0, 0 },
		{ "box with y0 above y1 is empty", 8, 8, 100, 1, 6, 4, 2, DHW_TAKEN, 0, 0, 0, 0 },
	};
	for (unsigned i = 0; i < sizeof t / sizeof t[0]; i++) {
		r->w = t[i].w; r->h = t[i].h; r->scale_pct = t[i].sc; r->x0 = t[i].x0; r->y0 = t[i].y0; r->x1 = t[i].x1; r->y1 = t[i].y1; r->notify = 0xF0;
		int st = dhw_take(r, MW, MW, &f);
		char nm[96]; snprintf(nm, sizeof nm, "take: %s", t[i].name);
		CHECK(nm, st == t[i].want && (st == DHW_BAD || (f.x0 == t[i].bx0 && f.y0 == t[i].by0 && f.x1 == t[i].bx1 && f.y1 == t[i].by1 && f.notify == 1)) && r->x1 == 0 && r->notify == 0 && ((r->lock_g | r->lock_p) == 0));
	}
	r->w = 8; r->h = 8; r->scale_pct = 100; r->x1 = 8; r->y1 = 8; probe_region = r; counting = 1; memset(reads, 0, sizeof reads);
	dhw_take(r, MW, MW, &f); counting = 0; unsigned most = 0; for (int i = 32; i < 41; i++) if (reads[i] > most) most = reads[i];
	CHECK("take reads every shared field exactly once", most == 1);
	r->w = 8; r->h = 8; r->scale_pct = 100; poke_addr = &r->w; poke_val = 99999;
	CHECK("a field changed right after it was read does not change the answer", dhw_take(r, MW, MW, &f) == DHW_TAKEN && f.w == 8);
	poke_addr = 0; probe_region = 0;
	munmap(r, dhw_region_bytes(MW, MW));
}

static void test_lock(void) {
	enum { MW = 16 };
	dhw_region *r = mk(MW, MW); dhw_frame f; uint32_t *s = img(8, 8, 1); dh_present_desc d = D(8, 8, 8, 100);
	r->lock_p = 1; pauses = 0; // a provider that stalls, or died: its word is never cleared
	CHECK("holder stalls: a present times out after max_tries pauses, and gives its own word back", dhw_publish(r, MW, MW, &d, s, 256, 0, 0, 0, &W_SHORT) == DH_E_TIMEOUT && pauses == 5 && r->present_count == 0 && r->lock_g == 0);
	uint32_t w, h, c; uint8_t out[256];
	r->lock_p = 0; r->lock_g = 1; // a guest that stalls: the provider side's reader times out and leaves its own word clear
	CHECK("guest stalls: readback times out", dhw_readback(r, MW, MW, DH_PIX_BGRA_LE, DH_ALPHA_PREMUL, out, 256, 8, &w, &h, &c, &W_SHORT) == DH_E_TIMEOUT && r->lock_p == 0);
	r->lock_g = 0; r->lock_p = 1;
	pauses = 0;
	CHECK("a provider that died with its word set: the pause reports it, the guest's word is cleared", dhw_publish(r, MW, MW, &d, s, 256, 0, 0, 0, &W_GONE) == DH_E_PROVIDER_GONE && pauses == 3 && r->lock_g == 0);
	r->lock_p = 0xDEADBEEFu;
	CHECK("garbage in the provider's word: a present times out", dhw_publish(r, MW, MW, &d, s, 256, 0, 0, 0, &W_SHORT) == DH_E_TIMEOUT);
	r->lock_p = 0; r->lock_g = 0xDEADBEEFu;
	CHECK("garbage in the guest's word: take is busy and does not change it", dhw_take(r, MW, MW, &f) == DHW_BUSY && r->lock_g == 0xDEADBEEFu && r->lock_p == 0);
	r->lock_g = 0; probe_region = r; lock_free_in_copy = 0;
	CHECK("a present holds the lock during the copy", dhw_publish(r, MW, MW, &d, s, 256, 0, 0, 0, &W) == DH_OK && !lock_free_in_copy && r->lock_g == 0 && r->lock_p == 0);
	r->w = 8; r->h = 8; r->scale_pct = 100; r->x1 = 8; r->y1 = 8; probe_region = 0;
	poke_addr = &r->lock_g; poke_val = 0xDEADBEEFu; // the guest scribbles on its word while the provider holds its own: no guest can stop the provider
	CHECK("a guest that ignores the lock: the take still completes and clears only its own word", dhw_take(r, MW, MW, &f) == DHW_TAKEN && r->lock_p == 0 && r->lock_g == 0xDEADBEEFu);
	r->lock_g = 0; poke_addr = 0;
	CHECK("both sides at once: the provider looks, sees the guest's word, and backs off", (r->lock_g = 1, dhw_lock_try(r, DHW_LOCK_PROVIDER) == 0 && r->lock_p == 0 && r->lock_g == 1));
	CHECK("the guest's word stays set when the provider backed off, and the guest gets in", dhw_lock_wait(r, DHW_LOCK_GUEST, &W_SHORT) == DH_OK && r->lock_g == 1);
	CHECK("while the guest is in, the provider is out", dhw_lock_try(r, DHW_LOCK_PROVIDER) == 0);
	dhw_unlock(r, DHW_LOCK_GUEST);
	CHECK("right after the guest's release the provider gets in", dhw_lock_try(r, DHW_LOCK_PROVIDER) == 1 && r->lock_p == 1);
	CHECK("while the provider is in, a guest's try fails and clears its word", dhw_lock_try(r, DHW_LOCK_GUEST) == 0 && r->lock_g == 0);
	dhw_unlock(r, DHW_LOCK_PROVIDER);
	CHECK("a lock the guest cleared early: the release leaves it free", dhw_take(r, MW, MW, &f) == DHW_TAKEN && r->lock_p == 0 && r->lock_g == 0);
	free(s); munmap(r, dhw_region_bytes(MW, MW));
}

static void test_readback(void) {
	enum { MW = 8 };
	dhw_region *r = mk(MW, MW); uint32_t w = 9, h = 9, c = 9; uint8_t out[8 * 8 * 4]; memset(out, 0, sizeof out);
	CHECK("readback of a window nobody presented to: 0x0, count 0", dhw_readback(r, MW, MW, DH_PIX_BGRA_LE, DH_ALPHA_PREMUL, out, sizeof out, 4, &w, &h, &c, &W) == DH_OK && !w && !h && !c);
	pub(r, MW, MW, 4, 2, 100, 0x11223344u, 0, 0, 0); // little-endian word: bytes 44 33 22 11
	CHECK("readback BGRA_LE keeps the bytes", dhw_readback(r, MW, MW, DH_PIX_BGRA_LE, DH_ALPHA_PREMUL, out, sizeof out, 4, &w, &h, &c, &W) == DH_OK && w == 4 && h == 2 && c == 1 && !memcmp(out, "\x44\x33\x22\x11", 4) && !memcmp(out + 28, "\x44\x33\x22\x11", 4));
	dhw_readback(r, MW, MW, DH_PIX_BGRA_LE, DH_ALPHA_OPAQUE_X, out, sizeof out, 4, &w, &h, &c, &W);
	CHECK("readback OPAQUE_X sets alpha to 255", !memcmp(out, "\x44\x33\x22\xFF", 4));
	dhw_readback(r, MW, MW, DH_PIX_ARGB_BE, DH_ALPHA_PREMUL, out, sizeof out, 4, &w, &h, &c, &W);
	CHECK("readback ARGB_BE gives B,G,R,A (bytes A,R,G,B in memory)", !memcmp(out, "\x11\x22\x33\x44", 4));
	CHECK("readback ARGB_BE with OPAQUE_X", (dhw_readback(r, MW, MW, DH_PIX_ARGB_BE, DH_ALPHA_OPAQUE_X, out, sizeof out, 4, &w, &h, &c, &W), !memcmp(out, "\x11\x22\x33\xFF", 4)));
	w = h = 0;
	CHECK("readback into 31 bytes: DH_E_TOO_BIG with w and h filled in", dhw_readback(r, MW, MW, DH_PIX_BGRA_LE, DH_ALPHA_PREMUL, out, 31, 4, &w, &h, &c, &W) == DH_E_TOO_BIG && w == 4 && h == 2 && ((r->lock_g | r->lock_p) == 0));
	CHECK("readback with an unknown pixel order is DH_E_INVAL", dhw_readback(r, MW, MW, 3, DH_ALPHA_PREMUL, out, sizeof out, 4, &w, &h, &c, &W) == DH_E_INVAL && ((r->lock_g | r->lock_p) == 0));
	r->w = 0x10000; CHECK("readback of a hostile size is DH_E_FAULT", dhw_readback(r, MW, MW, DH_PIX_BGRA_LE, DH_ALPHA_PREMUL, out, sizeof out, 4, &w, &h, &c, &W) == DH_E_FAULT);
	munmap(r, dhw_region_bytes(MW, MW));
}

static void test_readback_stride(void) { // max_w above 16: the region's row stride is not the frame's, and the caller's is its own
	enum { MW = 32 };
	dhw_region *r = mk(MW, MW); uint32_t src[8] = { 1, 1, 1, 1, 2, 2, 2, 2 }, out[12], w = 0, h = 0, c = 0; dh_present_desc d = D(4, 2, 4, 100);
	dhw_publish(r, MW, MW, &d, src, 32, 0, 0, 0, &W); memset(out, 0xEE, sizeof out);
	int32_t st = dhw_readback(r, MW, MW, DH_PIX_BGRA_LE, DH_ALPHA_PREMUL, out, 40, 6, &w, &h, &c, &W);
	CHECK("readback honours stride_px: row 1 starts 6 pixels in, the gap is untouched", st == DH_OK && out[0] == 1 && out[3] == 1 && out[4] == 0xEEEEEEEEu && out[5] == 0xEEEEEEEEu && out[6] == 2 && out[9] == 2 && out[10] == 0xEEEEEEEEu);
	CHECK("readback: the last row needs only w pixels, 39 bytes is DH_E_TOO_BIG", dhw_readback(r, MW, MW, DH_PIX_BGRA_LE, DH_ALPHA_PREMUL, out, 39, 6, &w, &h, &c, &W) == DH_E_TOO_BIG && w == 4 && h == 2);
	CHECK("readback: a stride below the width is DH_E_INVAL", dhw_readback(r, MW, MW, DH_PIX_BGRA_LE, DH_ALPHA_PREMUL, out, 48, 3, &w, &h, &c, &W) == DH_E_INVAL && ((r->lock_g | r->lock_p) == 0));
	CHECK("readback: a stride whose size overflows 32 bits is DH_E_TOO_BIG", dhw_readback(r, MW, MW, DH_PIX_BGRA_LE, DH_ALPHA_PREMUL, out, 48, 0xFFFFFFFFu, &w, &h, &c, &W) == DH_E_TOO_BIG);
	munmap(r, dhw_region_bytes(MW, MW));
}

enum { SW = 128, ROUNDS = 1500 };
static dhw_region *sr; static atomic_int done, bad_colour, count_back;
static void *presenter(void *a) {
	(void)a; uint32_t *s = img(SW, SW, 0);
	dh_rect g[16]; for (int i = 0; i < 16; i++) g[i] = (dh_rect){ (i % 4) * 32, (i / 4) * 32, 32, 32 };
	for (uint32_t i = 1; i <= ROUNDS; i++) {
		for (size_t k = 0; k < (size_t)SW * SW; k++) s[k] = i * 0x01010101u;
		dh_present_desc d = D(SW, SW, SW, 100);
		if (dhw_publish(sr, SW, SW, &d, s, SW * SW * 4, g, i == 1 ? 0 : 16, i & 1, &W) != DH_OK) atomic_store(&bad_colour, 1);
	}
	free(s); atomic_store(&done, 1); return 0;
}
static void *reader(void *a) { // the provider: takes, and reads the pixels back, only ever under the lock
	(void)a; uint32_t *o = malloc((size_t)SW * SW * 4), last = 0; dhw_frame f;
	for (long it = 0; it < 20000000 && !atomic_load(&done); it++) {
		uint32_t w, h, c;
		if (it & 1) { if (dhw_take(sr, SW, SW, &f) == DHW_BAD && f.w) atomic_store(&bad_colour, 1); continue; }
		if (dhw_readback(sr, SW, SW, DH_PIX_BGRA_LE, DH_ALPHA_PREMUL, o, SW * SW * 4, SW, &w, &h, &c, &W) != DH_OK || !w) continue;
		for (size_t k = 1; k < (size_t)SW * SW; k++) if (o[k] != o[0]) { atomic_store(&bad_colour, 1); break; }
		if ((int32_t)(c - last) < 0) atomic_store(&count_back, 1);
		last = c;
	}
	free(o); return 0;
}
// The two-word lock between two real threads: a guest that waits and a provider that only tries. Inside the lock each side checks that
// nobody else is inside (exclusion), the guest writes two words that the provider reads back (the data written before the guest's release
// is seen after the provider's acquire), and the provider reads them in order.
enum { LR = 400000 };
static dhw_region *lr; static atomic_int lin, lviol, ldone; static atomic_uint lda, ldb; static atomic_uint lprov_in;
static void *lguest(void *a) {
	(void)a; dhw_wait wt = { 1u << 30, NULL, NULL };
	for (uint32_t i = 1; i <= LR; i++) {
		if (dhw_lock_wait(lr, DHW_LOCK_GUEST, &wt) != DH_OK) { atomic_store(&lviol, 1); break; }
		if (atomic_exchange_explicit(&lin, 1, memory_order_relaxed)) atomic_store(&lviol, 1);
		for (volatile int k = 0; k < 30; k++) { } // long enough for an overlap to be seen
		atomic_store_explicit(&lda, i, memory_order_relaxed); atomic_store_explicit(&ldb, i, memory_order_relaxed);
		atomic_store_explicit(&lin, 0, memory_order_relaxed);
		dhw_unlock(lr, DHW_LOCK_GUEST);
		if (i % 100 == 0) { // an honest guest does other work between presents: the provider then gets in, every time it is asked to
			uint32_t seen = atomic_load(&lprov_in);
			for (long k = 0; k < 200000000L && atomic_load(&lprov_in) == seen; k++) sched_yield();
			if (atomic_load(&lprov_in) == seen) atomic_store(&lviol, 3);
		}
	}
	atomic_store(&ldone, 1); return 0;
}
static void *lprov(void *a) {
	(void)a; uint32_t last = 0;
	while (!atomic_load(&ldone)) {
		if (!dhw_lock_try(lr, DHW_LOCK_PROVIDER)) continue;
		if (atomic_exchange_explicit(&lin, 1, memory_order_relaxed)) atomic_store(&lviol, 1);
		for (volatile int k = 0; k < 30; k++) { }
		uint32_t x = atomic_load_explicit(&lda, memory_order_relaxed), y = atomic_load_explicit(&ldb, memory_order_relaxed);
		if (x != y || x < last) atomic_store(&lviol, 2);
		last = x; atomic_fetch_add(&lprov_in, 1);
		atomic_store_explicit(&lin, 0, memory_order_relaxed);
		dhw_unlock(lr, DHW_LOCK_PROVIDER);
	}
	return 0;
}
static void test_exclusion(void) {
	lr = mk(16, 16); pthread_t a, b;
	pthread_create(&a, 0, lguest, 0); pthread_create(&b, 0, lprov, 0); pthread_join(a, 0); pthread_join(b, 0);
	CHECK("lock between two threads: never both inside", atomic_load(&lviol) != 1);
	CHECK("lock between two threads: what the guest wrote before its release is what the provider reads after its acquire", atomic_load(&lviol) != 2);
	CHECK("lock between two threads: the guest always gets in, and the provider gets in once the guest lets go for a moment", atomic_load(&lda) == LR && atomic_load(&lviol) != 3 && atomic_load(&lprov_in) >= LR / 100);
	CHECK("lock between two threads: both words are clear at the end", lr->lock_g == 0 && lr->lock_p == 0);
}
// The store-buffering shape, for the fence and for the acquire load of the lock: both sides set their own word and then look at the other's,
// at the same moment. Each side holds what it took until the other one has tried too, so two successes in one round are two holders at once.
#if defined(__SANITIZE_THREAD__) || __has_feature(thread_sanitizer)
#define SBR 200000 /* ThreadSanitizer is slow */
#else
#define SBR 2000000
#endif
static _Atomic uint32_t sb_seq[2], sb_done[2], sb_both;
static _Atomic uint8_t sb_got[2];
static dhw_region *sb_r;
static void *sb_side(void *a) {
	uint32_t t = (uint32_t)(uintptr_t)a, who = t ? DHW_LOCK_PROVIDER : DHW_LOCK_GUEST;
	for (uint32_t i = 0; i < SBR; i++) {
		atomic_store_explicit(&sb_seq[t], 3 * i + 1, memory_order_release);
		while (atomic_load_explicit(&sb_seq[1 - t], memory_order_acquire) < 3 * i + 1) ;
		int got = dhw_lock_try(sb_r, who);
		atomic_store_explicit(&sb_got[t], (uint8_t)got, memory_order_relaxed);
		atomic_store_explicit(&sb_done[t], 3 * i + 1, memory_order_release);
		while (atomic_load_explicit(&sb_done[1 - t], memory_order_acquire) < 3 * i + 1) ;
		if (t == 0 && atomic_load_explicit(&sb_got[0], memory_order_relaxed) && atomic_load_explicit(&sb_got[1], memory_order_relaxed)) atomic_fetch_add(&sb_both, 1);
		if (got) dhw_unlock(sb_r, who);
		atomic_store_explicit(&sb_seq[t], 3 * i + 3, memory_order_release); // both have let go of the lock words
		while (atomic_load_explicit(&sb_seq[1 - t], memory_order_acquire) < 3 * i + 3) ;
	}
	return 0;
}
static void test_litmus(void) {
	sb_r = mk(16, 16); pthread_t a, b; atomic_store(&sb_both, 0);
	pthread_create(&a, 0, sb_side, (void *)0); pthread_create(&b, 0, sb_side, (void *)1); pthread_join(a, 0); pthread_join(b, 0);
	CHECK("lock: two threads trying at the same moment, 2,000,000 rounds: the two never both get in", atomic_load(&sb_both) == 0);
	munmap(sb_r, dhw_region_bytes(16, 16));
}
// readback writes no word and is a sequence check: a present that lands during the copy is a retry, never a mixed frame.
static dhw_region *pr_r; static uint32_t pr_pauses;
static int32_t pause_clear_g(uint32_t i, void *ctx) { (void)i; (void)ctx; pr_pauses++; __atomic_store_n(&pr_r->lock_g, 0u, __ATOMIC_RELEASE); return 0; }
static int32_t pause_plain(uint32_t i, void *ctx) { (void)i; (void)ctx; pr_pauses++; return 0; }
static void test_readback_seq(void) {
	enum { MW = 16 };
	dhw_region *r = mk(MW, MW); uint32_t *s = img(8, 8, 1); dh_present_desc d = D(8, 8, 8, 100); dhw_wait wt = { 6, pause_plain, 0 }, wc = { 6, pause_clear_g, 0 };
	uint32_t w, h, c; uint8_t out[256];
	dhw_publish(r, MW, MW, &d, s, 256, 0, 0, 0, &W); pr_r = r;
	// the count changes right after it was read (a whole present landed in the copy): one retry, and the answer carries the new count
	pr_pauses = 0; poke_skip = 2; poke_addr = &r->present_count; poke_val = r->present_count + 7;
	int32_t st = dhw_readback(r, MW, MW, DH_PIX_BGRA_LE, DH_ALPHA_PREMUL, out, 256, 8, &w, &h, &c, &wt);
	CHECK("readback: a present that landed in the copy is a retry, and the answer has its count", st == DH_OK && pr_pauses == 1 && c == 1 + 7);
	// a guest takes its word right after the count was read: the end check sees it, one retry
	pr_pauses = 0; poke_skip = 2; poke_addr = &r->lock_g; poke_val = 1;
	st = dhw_readback(r, MW, MW, DH_PIX_BGRA_LE, DH_ALPHA_PREMUL, out, 256, 8, &w, &h, &c, &wc);
	CHECK("readback: a present that holds its word at the end of the copy is a retry", st == DH_OK && pr_pauses == 1);
	r->lock_p = 0xDEADBEEFu; r->lock_g = 0;
	CHECK("readback looks at the guest's word only: the provider's word is not its business", dhw_readback(r, MW, MW, DH_PIX_BGRA_LE, DH_ALPHA_PREMUL, out, 256, 8, &w, &h, &c, &wt) == DH_OK && r->lock_p == 0xDEADBEEFu);
	munmap(r, dhw_region_bytes(MW, MW));
}
// The acquire: after the lock is taken the provider reads the guest's data as the FIRST thing, with no other work in between. The guest writes
// two words under its lock; the provider must never see one of them from before and one from after.
#if defined(__SANITIZE_THREAD__) || __has_feature(thread_sanitizer)
#define AQR 100000 /* ThreadSanitizer is slow */
#else
#define AQR 3000000
#endif
// On a busy Mac the thread that holds the lock can lose its turn for longer than many looks take: after a while the other one gives up its own.
static int32_t yielding(uint32_t n, void *c) { (void)c; if (n > 1000) sched_yield(); return DH_OK; }
static dhw_region *aq_r; static _Atomic uint32_t aq_bad, aq_late, aq_done;
static void *aq_guest(void *a) {
	(void)a; dhw_wait wt = { 20000000u, yielding, NULL };
	for (uint32_t i = 1; i <= AQR; i++) {
		if (dhw_lock_wait(aq_r, DHW_LOCK_GUEST, &wt) != DH_OK) { atomic_store(&aq_late, 1); break; } // a lock that is never free ends the case, it does not hang it
		__atomic_store_n(&aq_r->x0, i, __ATOMIC_RELAXED); __atomic_store_n(&aq_r->x1, i, __ATOMIC_RELAXED);
		dhw_unlock(aq_r, DHW_LOCK_GUEST);
	}
	atomic_store(&aq_done, 1); return 0;
}
static void *aq_provider(void *a) {
	(void)a;
	while (!atomic_load(&aq_done)) {
		if (!dhw_lock_try(aq_r, DHW_LOCK_PROVIDER)) continue;
		uint32_t x = __atomic_load_n(&aq_r->x0, __ATOMIC_RELAXED), y = __atomic_load_n(&aq_r->x1, __ATOMIC_RELAXED);
		dhw_unlock(aq_r, DHW_LOCK_PROVIDER);
		if (x != y) atomic_store(&aq_bad, 1);
	}
	return 0;
}
static void test_acquire_data(void) {
	aq_r = mk(16, 16); pthread_t a, b; atomic_store(&aq_bad, 0); atomic_store(&aq_late, 0); atomic_store(&aq_done, 0);
	pthread_create(&a, 0, aq_guest, 0); pthread_create(&b, 0, aq_provider, 0); pthread_join(a, 0); pthread_join(b, 0);
	CHECK("lock: the data read first after the lock is never half from before and half from after", !atomic_load(&aq_bad));
	CHECK("lock: a lock that the other side gives back again and again is got", !atomic_load(&aq_late));
	munmap(aq_r, dhw_region_bytes(16, 16));
}

// What the provider does with a frame: it takes the lock and then reads the pixels as plain memory. Only this shows ThreadSanitizer the lock as what
// keeps the two apart (dhw_readback reads beside the lock on purpose, and is not watched): a release or a present without it is a race here.
enum { LPR = 500 };
static dhw_region *lp_r; static _Atomic uint32_t lp_bad, lp_late, lp_done, lp_seen;
static void *lp_guest(void *a) {
	(void)a; uint32_t px[16 * 16]; dhw_wait wt = { 20000000u, yielding, NULL };
	for (uint32_t i = 1; i <= LPR || (i < 1000 * LPR && !atomic_load(&lp_seen)); i++) { // on a busy Mac the other thread may not have had the lock yet
		for (int k = 0; k < 16 * 16; k++) px[k] = 0xFF000000u | (i & 0xFFFFFFu);
		dh_present_desc d = D(16, 16, 16, 100); if (dhw_publish(lp_r, 16, 16, &d, px, sizeof px, NULL, 0, 0, &wt) != DH_OK) { atomic_store(&lp_late, 1); break; }
		sched_yield(); // with the lock free: the other side only tries
	}
	atomic_store(&lp_done, 1); return 0;
}
static void *lp_provider(void *a) {
	(void)a; const uint8_t *base = (const uint8_t *)lp_r + DHW_OFF_PIXELS; size_t st = dhw_stride(16);
	while (!atomic_load(&lp_done)) {
		if (!dhw_lock_try(lp_r, DHW_LOCK_PROVIDER)) continue;
		uint32_t x, y; memcpy(&x, base, 4); memcpy(&y, base + 15 * st + 15 * 4, 4);
		dhw_unlock(lp_r, DHW_LOCK_PROVIDER);
		if (x != y) atomic_store(&lp_bad, 1); else if (x) atomic_fetch_add(&lp_seen, 1);
	}
	return 0;
}
static void test_locked_pixels(void) {
	lp_r = mk(16, 16); pthread_t a, b; atomic_store(&lp_bad, 0); atomic_store(&lp_late, 0); atomic_store(&lp_done, 0); atomic_store(&lp_seen, 0);
	pthread_create(&b, 0, lp_provider, 0); pthread_create(&a, 0, lp_guest, 0); pthread_join(a, 0); pthread_join(b, 0);
	CHECK("lock: pixels read under the lock are of one present", !atomic_load(&lp_bad)); CHECK("lock: both sides get it", !atomic_load(&lp_late) && atomic_load(&lp_seen));
	munmap(lp_r, dhw_region_bytes(16, 16));
}

static void test_threads(void) {
	sr = mk(SW, SW); pthread_t a, b, b2, b3; atomic_store(&done, 0);
	pthread_create(&a, 0, presenter, 0); pthread_create(&b, 0, reader, 0); pthread_create(&b2, 0, reader, 0); pthread_create(&b3, 0, reader, 0);
	pthread_join(a, 0); pthread_join(b, 0); pthread_join(b2, 0); pthread_join(b3, 0);
	CHECK("two threads: every frame read back has one colour", !atomic_load(&bad_colour));
	CHECK("two threads: the count never goes back, and all presents landed", !atomic_load(&count_back) && sr->present_count == ROUNDS && ((sr->lock_g | sr->lock_p) == 0));
	munmap(sr, dhw_region_bytes(SW, SW));
}

int main(void) {
	test_layout(); test_rects(); test_hostile_present(); test_late_change(); test_guard_page(); test_none_and_wait(); test_take(); test_lock(); test_exclusion(); test_litmus(); test_acquire_data(); test_locked_pixels(); test_readback_seq(); test_readback(); test_readback_stride(); test_threads();
	puts(fails ? "shm_test: FAILED" : "shm_test: ok");
	return fails != 0;
}
