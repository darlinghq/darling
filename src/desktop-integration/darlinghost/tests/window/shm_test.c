// SPDX-License-Identifier: GPL-3.0-only
// Unit tests of dh_window_shm.h on plain memory: layout, publish and take. Prints "ok   case" or "FAIL case", exits 1 on any FAIL.
#include <sched.h>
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
#define CHECK(name, cond) do { if (cond) printf("ok   %s\n", name); else { printf("FAIL %s\n", name); fails++; } } while (0)

static dhw_region *probe_region; // set: a copy that finds the lock free breaks the rule that a present holds it
static int lock_free_in_copy;
static uint32_t *poke_addr, poke_val; // written once, right after the first state load
static uint32_t reads[64]; static int counting;

static uint32_t t_load(const uint32_t *p) {
	uint32_t v = __atomic_load_n(p, __ATOMIC_RELAXED);
	if (counting && probe_region) { ptrdiff_t o = (const uint8_t *)p - (const uint8_t *)probe_region; if (o >= 0 && o < 256) reads[o / 4]++; }
	if (poke_addr) { __atomic_store_n(poke_addr, poke_val, __ATOMIC_RELAXED); poke_addr = 0; }
	return v;
}
static void t_copy(void *d, const void *s, size_t n) {
	if (probe_region && dhw_lock_try(probe_region, 3)) { lock_free_in_copy = 1; dhw_unlock(probe_region, 3); }
	memcpy(d, s, n);
}
static void pause_yield(uint32_t i, void *ctx) { (void)i; (void)ctx; sched_yield(); }
static const dhw_wait W = { 100000, pause_yield, 0 };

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
		{ "rect y + h past the frame", D(8, 8, 8, 100), 4096, { 0, 7, 1, 2 }, 1, DH_E_INVAL },
		{ "17 rects", D(8, 8, 8, 100), 4096, { 0, 0, 1, 1 }, 17, DH_E_LIMIT },
	};
	for (unsigned i = 0; i < sizeof t / sizeof t[0]; i++) {
		dh_rect rcs[17]; for (int k = 0; k < 17; k++) rcs[k] = t[i].rc;
		int32_t st = dhw_publish(r, MW, MW, &t[i].d, s, t[i].bytes < 4096 ? t[i].bytes : 4096, rcs, t[i].n, 0, &W);
		char nm[96]; snprintf(nm, sizeof nm, "hostile present: %s refused, nothing presented", t[i].name);
		CHECK(nm, st == t[i].want && r->present_count == cnt && px(r, MW, 0, 0) == 7 && r->lock == 0);
	}
	dh_present_desc d = D(8, 8, 8, 100);
	CHECK("NULL rects with n > 0 is DH_E_INVAL, before the limit", dhw_publish(r, MW, MW, &d, s, 256, 0, 17, 0, &W) == DH_E_INVAL);
	free(s); munmap(r, dhw_region_bytes(MW, MW));
}

static void test_take(void) {
	enum { MW = 16 };
	dhw_region *r = mk(MW, MW); dhw_frame f; dhw_lock_try(r, DHW_LOCK_GUEST);
	CHECK("take while the lock is held: busy, and it does not wait", dhw_take(r, MW, MW, &f) == DHW_BUSY && r->lock == DHW_LOCK_GUEST);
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
		CHECK(nm, st == t[i].want && (st == DHW_BAD || (f.x0 == t[i].bx0 && f.y0 == t[i].by0 && f.x1 == t[i].bx1 && f.y1 == t[i].by1 && f.notify == 1)) && r->x1 == 0 && r->notify == 0 && r->lock == 0);
	}
	r->w = 8; r->h = 8; r->scale_pct = 100; r->x1 = 8; r->y1 = 8; probe_region = r; counting = 1; memset(reads, 0, sizeof reads);
	dhw_take(r, MW, MW, &f); counting = 0; unsigned most = 0; for (int i = 32; i < 41; i++) if (reads[i] > most) most = reads[i];
	CHECK("take reads every shared field exactly once", most == 1);
	r->w = 8; r->h = 8; r->scale_pct = 100; poke_addr = &r->w; poke_val = 99999;
	CHECK("a field changed right after it was read does not change the answer", dhw_take(r, MW, MW, &f) == DHW_TAKEN && f.w == 8);
	poke_addr = 0; probe_region = 0;
	munmap(r, dhw_region_bytes(MW, MW));
}

int main(void) {
	test_layout(); test_rects(); test_hostile_present(); test_take();
	puts(fails ? "shm_test: FAILED" : "shm_test: ok");
	return fails != 0;
}
