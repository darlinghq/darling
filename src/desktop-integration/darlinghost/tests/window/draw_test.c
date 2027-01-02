// SPDX-License-Identifier: GPL-3.0-only
// Tests of dh_draw on real IOSurfaces and a plain-memory region: no window server, no screen. Prints "ok   case" or "FAIL case"; exit 1 on any FAIL.
// Every surface is compared with a reference the test computes itself from the region's pixels.
#include <CoreFoundation/CoreFoundation.h>
#include <pthread.h>
#include <sched.h>
#include <signal.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <malloc/malloc.h>
#include <sys/mman.h>
#include <sys/sysctl.h>
#include <unistd.h>
#include "dh_draw.h"

static int fails;
static const char *cur = "(no case)";
#define CHECK(name, cond) do { if (cond) printf("ok   %s\n", name); else { printf("FAIL %s\n", name); fails++; } } while (0)

static dhw_region *R; static uint32_t MW, MH;
static dhd *D; static dhd_limit LC, LP;
static IOSurfaceRef last; static int nho; static uint32_t ho_w, ho_h, ho_bad, ho_sc, ho_locked;
static uint64_t clk, clk_calls, clk_step = 500000;
static uint32_t poke_sc; static uint64_t ncreate, create_unc, each_chk, nonres; static int check_res, read_poke; static int touch_seen, touch_locked, flip_left; static uint32_t flip_w[4], flip_h[4];
static uint64_t steal_cap; static int steal_on_rel;

static void on_ho(void *ctx, IOSurfaceRef s, uint32_t w, uint32_t h, uint32_t sc) {
	(void)ctx; ho_sc = sc;
	if (__atomic_load_n(&R->lock_p, __ATOMIC_RELAXED) != 0) ho_locked++;
	if (w < 1 || w > MW || h < 1 || h > MH) ho_bad++;
	if (last) CFRelease(last);
	last = s; nho++; ho_w = w; ho_h = h;
}
static uint64_t on_clk(void *ctx) { (void)ctx; clk_calls++; return clk += clk_step; }
static void on_trace(void *ctx, int ev) {
	(void)ctx;
	if (ev == DHD_T_READ && poke_sc) { R->scale_pct = poke_sc; poke_sc = 0; }
	if (ev == DHD_T_RELEASE && steal_on_rel) { steal_on_rel = 0; uint64_t u = __atomic_load_n(&LP.used, __ATOMIC_RELAXED); if (u < LP.cap) { steal_cap = LP.cap - u; __atomic_fetch_add(&LP.used, steal_cap, __ATOMIC_RELAXED); __atomic_fetch_add(&LC.used, steal_cap, __ATOMIC_RELAXED); } }
	if (ev == DHD_T_CREATE) { ncreate++; if (LC.used < ncreate * each_chk) create_unc++; }
	if (ev == DHD_T_TOUCH && check_res) { // every page of the new pair is resident now
		for (uint32_t i = 0; i < 2; i++) {
			IOSurfaceRef s = dhd_peek(D, i); if (!s) continue; IOSurfaceLock(s, kIOSurfaceLockReadOnly, NULL);
			size_t n = IOSurfaceGetAllocSize(s), pg = (size_t)sysconf(_SC_PAGESIZE); char *vec = malloc(n / pg + 1);
			if (mincore(IOSurfaceGetBaseAddress(s), n, vec) == 0) for (size_t k = 0; k < (n + pg - 1) / pg; k++) if (!(vec[k] & 1)) nonres++;
			free(vec); IOSurfaceUnlock(s, kIOSurfaceLockReadOnly, NULL);
		}
	}
	if (ev == DHD_T_READ && read_poke) { R->w = 200; R->h = 200; read_poke = 0; } // the guest changes the size right after the provider read it
	if (ev == DHD_T_TOUCH) { // the guest presents a new size while the new surfaces are made
		touch_seen++; if (__atomic_load_n(&R->lock_p, __ATOMIC_RELAXED) != 0) touch_locked++;
		if (flip_left) { flip_left--; R->w = flip_w[flip_left]; R->h = flip_h[flip_left]; }
	}
}
static void on_segv(int sig) { (void)sig; printf("FAIL %s: access outside the region or a surface\n", cur); fflush(stdout); _exit(1); }

static dhw_region *mkr(uint32_t mw, uint32_t mh) { // the region ends exactly at a guard page
	long pg = sysconf(_SC_PAGESIZE); size_t n = dhw_region_bytes(mw, mh), map = ((n + pg - 1) / pg + 1) * pg;
	uint8_t *b = mmap(0, map, PROT_READ | PROT_WRITE, MAP_ANON | MAP_PRIVATE, -1, 0);
	if (b == MAP_FAILED) exit(2);
	mprotect(b + map - pg, pg, PROT_NONE);
	return (dhw_region *)(b + map - pg - n);
}
static uint8_t *rpx(uint32_t x, uint32_t y) { return (uint8_t *)R + DHW_OFF_PIXELS + (size_t)y * dhw_stride(MW) + (size_t)x * 4; }
static void setup(uint32_t mw, uint32_t mh, uint32_t order, uint32_t alpha, uint64_t cap, int crc) {
	if (D) dhd_free(D);
	if (last) CFRelease(last);
	last = 0; nho = 0; ho_locked = 0; touch_seen = touch_locked = 0; clk_calls = 0; flip_left = 0; steal_on_rel = 0; steal_cap = 0;
	MW = mw; MH = mh; R = mkr(mw, mh); clk_step = 500000;
	LC = (dhd_limit){ cap, 0 }; LP = (dhd_limit){ cap, 0 };
	dhd_cfg c = { R, mw, mh, order, alpha, &LC, &LP, { 0, on_ho, on_clk, on_trace }, crc };
	D = dhd_new(&c);
}
// The guest side by hand: fill a rect of the region with bytes from f(x,y), set the header as publish would.
static uint32_t seed = 1;
static uint32_t rnd(void) { seed = seed * 1664525u + 1013904223u; return seed >> 8; }
static void put(uint32_t x, uint32_t y, uint32_t w, uint32_t h) { for (uint32_t j = y; j < y + h; j++) for (uint32_t i = x; i < x + w; i++) { uint32_t v = rnd() | 0x01000000u; memcpy(rpx(i, j), &v, 4); } }
static void hdr(uint32_t w, uint32_t h, uint32_t sc) { R->w = w; R->h = h; R->scale_pct = sc; R->present_count++; }
static dhw_frame F(uint32_t w, uint32_t h, uint32_t x0, uint32_t y0, uint32_t x1, uint32_t y1) { dhw_frame f = { w, h, 100, 1, x0, y0, x1, y1, 0 }; return f; }
static int draw(const dhw_frame *f, dhd_result *o) { int st = dhd_draw(D, f, o); return st; }
static void on_screen(void) { if (last) dhd_contents_set(D, last); }

// Expected BGRA of a region pixel, written independently of the row function.
static void want(uint32_t x, uint32_t y, uint32_t order, uint32_t alpha, uint8_t out[4]) {
	const uint8_t *p = rpx(x, y);
	if (order == DH_PIX_BGRA_LE) { out[0] = p[0]; out[1] = p[1]; out[2] = p[2]; out[3] = p[3]; }
	else { out[0] = p[3]; out[1] = p[2]; out[2] = p[1]; out[3] = p[0]; }
	if (alpha == DH_ALPHA_OPAQUE_X) out[3] = 255;
}
// Differing pixels between surface s and the region, plus bytes written in the row padding.
static int diff(IOSurfaceRef s, uint32_t w, uint32_t h, uint32_t order, uint32_t alpha) {
	int bad = 0;
	if (IOSurfaceGetWidth(s) != w || IOSurfaceGetHeight(s) != h) return -1;
	IOSurfaceLock(s, kIOSurfaceLockReadOnly, NULL);
	const uint8_t *b = IOSurfaceGetBaseAddress(s); size_t st = IOSurfaceGetBytesPerRow(s);
	for (uint32_t y = 0; y < h; y++) {
		for (uint32_t x = 0; x < w; x++) { uint8_t e[4]; want(x, y, order, alpha, e); if (memcmp(b + y * st + x * 4, e, 4)) bad++; }
		for (size_t i = (size_t)w * 4; i < st; i++) if (b[y * st + i]) bad++;
	}
	IOSurfaceUnlock(s, kIOSurfaceLockReadOnly, NULL);
	return bad;
}

static void test_basic(void) {
	dhd_cfg c = { 0 }; c.host.handover = on_ho;
	static dhw_region *r0; if (!r0) r0 = mkr(8, 8);
	c.r = r0; c.max_w = 8; c.max_h = 8; c.order = 3; c.alpha = DH_ALPHA_PREMUL; CHECK("new: an unknown pixel order is refused", !dhd_new(&c));
	c.order = DH_PIX_BGRA_LE; c.alpha = 0; CHECK("new: an unknown alpha mode is refused", !dhd_new(&c));
	c.alpha = DH_ALPHA_PREMUL; c.max_w = 0; CHECK("new: a zero size is refused", !dhd_new(&c));
	dhd_result o;
	cur = "first draw"; setup(100, 60, DH_PIX_BGRA_LE, DH_ALPHA_PREMUL, 1ull << 30, 0);
	put(0, 0, 100, 60); hdr(100, 60, 100); dhw_frame f = F(100, 60, 0, 0, 100, 60);
	CHECK("first draw: a surface of the frame's size is handed over", draw(&f, &o) == DHD_DREW && nho == 1 && ho_w == 100 && ho_h == 60 && o.w == 100 && o.h == 60);
	CHECK("first draw: BGRA pixels equal the region, padding untouched", diff(last, 100, 60, DH_PIX_BGRA_LE, DH_ALPHA_PREMUL) == 0);
	CHECK("the region lock is free after a draw", ((R->lock_g | R->lock_p) == 0));
	CHECK("new surfaces are written before the region lock is taken", touch_seen == 1 && touch_locked == 0);
	cur = "ARGB_BE"; setup(33, 17, DH_PIX_ARGB_BE, DH_ALPHA_PREMUL, 1ull << 30, 0);
	put(0, 0, 33, 17); hdr(33, 17, 100); f = F(33, 17, 0, 0, 33, 17); draw(&f, &o);
	CHECK("ARGB_BE words become BGRA", nho == 1 && diff(last, 33, 17, DH_PIX_ARGB_BE, DH_ALPHA_PREMUL) == 0);
	setup(33, 17, DH_PIX_ARGB_BE, DH_ALPHA_OPAQUE_X, 1ull << 30, 0);
	put(0, 0, 33, 17); hdr(33, 17, 100); draw(&f, &o);
	CHECK("OPAQUE_X gives alpha 255", nho == 1 && diff(last, 33, 17, DH_PIX_ARGB_BE, DH_ALPHA_OPAQUE_X) == 0);
}

static void test_damage(void) {
	dhd_result o; dhw_frame f;
	cur = "damage"; setup(64, 64, DH_PIX_BGRA_LE, DH_ALPHA_PREMUL, 1ull << 30, 0);
	put(0, 0, 64, 64); hdr(64, 64, 100); f = F(64, 64, 0, 0, 64, 64); draw(&f, &o); IOSurfaceRef a = last; CFRetain(a); on_screen();
	put(10, 10, 5, 5); hdr(64, 64, 100); f = F(64, 64, 10, 10, 15, 15); draw(&f, &o); IOSurfaceRef b = last; CFRetain(b);
	CHECK("damage: the second surface draws into a different surface", o.status == DHD_DREW && b != a && diff(b, 64, 64, DH_PIX_BGRA_LE, DH_ALPHA_PREMUL) == 0);
	on_screen();
	put(40, 40, 5, 5); hdr(64, 64, 100); f = F(64, 64, 40, 40, 45, 45);
	CHECK("damage: the first surface is free again once a later one is on screen", draw(&f, &o) == DHD_DREW && last == a);
	CHECK("damage: a surface gets the damage drawn into the other one too", diff(a, 64, 64, DH_PIX_BGRA_LE, DH_ALPHA_PREMUL) == 0);
	CFRelease(a); CFRelease(b);
	cur = "resize"; on_screen();
	put(0, 0, 40, 30); hdr(40, 30, 100); f = F(64, 64, 1, 1, 2, 2); // the frame taken was a small one at the old size; the region has a new size
	CHECK("a size change drawn with a small box gives the whole frame", draw(&f, &o) == DHD_DREW && o.w == 40 && o.h == 30 && diff(last, 40, 30, DH_PIX_BGRA_LE, DH_ALPHA_PREMUL) == 0);
	CHECK("a size change makes a new pair; the surface on screen stays counted", LC.used == 2ull * dhw_stride(40) * 30 + (uint64_t)dhw_stride(64) * 64 && LP.used == LC.used);
	setup(64, 64, DH_PIX_BGRA_LE, DH_ALPHA_PREMUL, 1ull << 30, 0); // both surfaces of the first size stay alive (handed over, not yet on screen)
	put(0, 0, 64, 64); hdr(64, 64, 100); f = F(64, 64, 0, 0, 64, 64); draw(&f, &o); put(5, 5, 1, 1); hdr(64, 64, 100); f = F(64, 64, 5, 5, 6, 6); draw(&f, &o);
	put(0, 0, 40, 30); hdr(40, 30, 100); f = F(64, 64, 0, 0, 1, 1); draw(&f, &o); on_screen(); // frames that still carry the old size
	put(0, 0, 64, 64); hdr(64, 64, 100); f = F(64, 64, 1, 1, 2, 2); // back at the first size, with a small box
	CHECK("a size that comes back draws the whole frame from a small box", draw(&f, &o) == DHD_DREW && o.w == 64 && dhd_live(D) == 3 && diff(last, 64, 64, DH_PIX_BGRA_LE, DH_ALPHA_PREMUL) == 0);
}

static void test_owner(void) {
	dhd_result o; dhw_frame f = F(64, 64, 0, 0, 64, 64);
	cur = "owner"; setup(64, 64, DH_PIX_BGRA_LE, DH_ALPHA_PREMUL, 1ull << 30, 0);
	put(0, 0, 64, 64); hdr(64, 64, 100); draw(&f, &o); IOSurfaceRef a = last; CFRetain(a); on_screen();
	put(0, 0, 64, 64); hdr(64, 64, 100); draw(&f, &o); IOSurfaceRef b = last; CFRetain(b);
	put(0, 0, 64, 64); uint32_t snap = dhd_surface_crc(a, 64, 64), snapb = dhd_surface_crc(b, 64, 64); hdr(64, 64, 100);
	CHECK("no surface free: retry in 8 ms, and neither surface is drawn into", draw(&f, &o) == DHD_LATER && o.retry_ms == 8 && nho == 2 && dhd_surface_crc(a, 64, 64) == snap && dhd_surface_crc(b, 64, 64) == snapb);
	CHECK("a handed-over surface that reports not in use is not drawn into", !IOSurfaceIsInUse(b) && nho == 2);
	dhd_contents_set(D, b);
	IOSurfaceIncrementUseCount(a);
	CHECK("a surface still in use is not drawn into", draw(NULL, &o) == DHD_LATER && nho == 2);
	IOSurfaceDecrementUseCount(a);
	CHECK("the damage stayed pending: the retry draws it", draw(NULL, &o) == DHD_DREW && nho == 3 && last == a && diff(a, 64, 64, DH_PIX_BGRA_LE, DH_ALPHA_PREMUL) == 0);
	CHECK("nothing pending is idle", draw(NULL, &o) == DHD_IDLE);
	CFRelease(a); CFRelease(b);
}

static void test_order(void) {
	dhd_result o; dhw_frame f = F(64, 64, 0, 0, 64, 64);
	cur = "order"; setup(64, 64, DH_PIX_BGRA_LE, DH_ALPHA_PREMUL, 1ull << 30, 0);
	put(0, 0, 64, 64); hdr(64, 64, 100); draw(&f, &o); IOSurfaceRef a = last; CFRetain(a);
	put(0, 0, 64, 64); hdr(64, 64, 100); draw(&f, &o); IOSurfaceRef b = last; CFRetain(b);
	dhd_contents_set(D, a); // main applies the older surface after the newer one was handed over
	hdr(64, 64, 100);
	CHECK("a surface set as contents does not free a newer one still on its way to main", draw(&f, &o) == DHD_LATER && nho == 2);
	dhd_contents_set(D, b);
	CHECK("once the newer one is set, the older is drawn into again", draw(NULL, &o) == DHD_DREW && last == a);
	CFRelease(a); CFRelease(b);
}

static void test_lock(void) {
	dhd_result o; dhw_frame f = F(64, 64, 0, 0, 64, 64);
	cur = "lock"; setup(64, 64, DH_PIX_BGRA_LE, DH_ALPHA_PREMUL, 1ull << 30, 0);
	put(0, 0, 64, 64); hdr(64, 64, 100); R->lock_g = 1; clk_calls = 0;
	CHECK("a held lock: one spin of at most 2 ms, then busy with a 1 ms retry", draw(&f, &o) == DHD_BUSY && o.retry_ms == 1 && clk_calls >= 2 && clk_calls <= 8);
	clk_calls = 0;
	CHECK("after a failure there is no spin", draw(NULL, &o) == DHD_BUSY && clk_calls == 0);
	R->lock_g = 0;
	CHECK("the lock free again: the pending damage is drawn", draw(NULL, &o) == DHD_DREW);
	on_screen(); put(0, 0, 64, 64); hdr(64, 64, 100); f = F(64, 64, 0, 0, 64, 64); R->lock_g = 1; clk_calls = 0;
	CHECK("after a success the spin is back", draw(&f, &o) == DHD_BUSY && clk_calls >= 2);
	R->lock_g = 0;
	cur = "restart"; setup(64, 64, DH_PIX_BGRA_LE, DH_ALPHA_PREMUL, 1ull << 30, 0); clk_step = 1000000000ull; // no backoff: only the restart rule is tested
	put(0, 0, 64, 64); hdr(64, 64, 100); f = F(64, 64, 0, 0, 64, 64);
	flip_left = 2; flip_w[1] = 50; flip_h[1] = 40; flip_w[0] = 30; flip_h[0] = 20; // first 50x40, then 30x20, each while the new surfaces were made
	CHECK("a size that changes twice: no more than one restart, left to the retry", draw(&f, &o) == DHD_LATER && o.retry_ms == 8 && nho == 0 && touch_seen == 2);
	put(0, 0, 30, 20); clk += 1000000000ull;
	CHECK("the retry draws at the last size", draw(NULL, &o) == DHD_DREW && o.w == 30 && o.h == 20 && diff(last, 30, 20, DH_PIX_BGRA_LE, DH_ALPHA_PREMUL) == 0);
}

static void test_bad(void) {
	dhd_result o; dhw_frame f = F(64, 64, 0, 0, 64, 64); const char *nm[6] = { "w 0", "w above max", "h 0", "h above max", "scale 49", "scale 401" };
	uint32_t vw[6] = { 0, 65, 64, 64, 64, 64 }, vh[6] = { 64, 64, 0, 65, 64, 64 }, vs[6] = { 100, 100, 100, 100, 49, 401 };
	setup(64, 64, DH_PIX_BGRA_LE, DH_ALPHA_PREMUL, 1ull << 30, 0);
	for (int i = 0; i < 6; i++) {
		char n[80]; snprintf(n, sizeof n, "bad frame: %s is skipped and the lock released", nm[i]); cur = "bad frame";
		put(0, 0, 64, 64); hdr(vw[i], vh[i], vs[i]);
		CHECK(n, draw(&f, &o) == DHD_BAD && nho == 0 && ((R->lock_g | R->lock_p) == 0));
	}
	put(0, 0, 64, 64); hdr(64, 64, 100);
	CHECK("a valid frame after bad ones draws", draw(&f, &o) == DHD_DREW && nho == 1);
	dhw_frame h = F(64, 64, 0, 0, 5000, 5000); cur = "hostile box"; on_screen(); put(0, 0, 64, 64); hdr(64, 64, 100);
	CHECK("a box far past the frame is clipped", draw(&h, &o) == DHD_DREW && diff(last, 64, 64, DH_PIX_BGRA_LE, DH_ALPHA_PREMUL) == 0);
	dhw_frame h2 = F(64, 64, 10, 10, 5, 5); dhw_frame h3 = F(64, 64, 0xFFFFFFF0u, 0, 0xFFFFFFFFu, 64); on_screen(); hdr(64, 64, 100);
	CHECK("an empty or inverted box draws nothing", draw(&h2, &o) == DHD_IDLE && draw(&h3, &o) == DHD_IDLE);
}

static void test_changed(void) {
	dhd_result o; dhw_frame f = F(50, 50, 0, 0, 50, 50); cur = "changed field";
	setup(200, 200, DH_PIX_BGRA_LE, DH_ALPHA_PREMUL, 1ull << 30, 0);
	put(0, 0, 200, 200); hdr(50, 50, 100); draw(&f, &o); on_screen();
	hdr(50, 50, 100); f = F(200, 200, 0, 0, 200, 200); read_poke = 1; draw(&f, &o);
	R->w = 50; R->h = 50;
	CHECK("a size field changed after it was read is not read again", o.status == DHD_DREW && o.w == 50 && diff(last, 50, 50, DH_PIX_BGRA_LE, DH_ALPHA_PREMUL) == 0);
}

static void test_limit(void) {
	dhd_result o; dhw_frame f = F(64, 64, 0, 0, 64, 64); uint64_t one = (uint64_t)dhw_stride(64) * 64, pair = 2 * one;
	cur = "limit"; setup(128, 128, DH_PIX_BGRA_LE, DH_ALPHA_PREMUL, pair, 0);
	put(0, 0, 64, 64); hdr(64, 64, 100); draw(&f, &o);
	CHECK("limit: a pair of surfaces is counted for the connection and the provider", LC.used == pair && LP.used == pair);
	on_screen(); put(0, 0, 64, 64); hdr(128, 64, 100); f = F(128, 64, 0, 0, 128, 64);
	CHECK("limit: a larger pair waits while the surface on screen is still counted", draw(&f, &o) == DHD_LATER && o.retry_ms == 8 && nho == 1 && LC.used == one && LP.used == one && dhd_live(D) == 1);
	LP.cap = 1; LC.cap = 1ull << 30;
	CHECK("limit: a provider refusal gives back the connection's share", draw(&f, &o) == DHD_LATER && LC.used == one);
	LP.cap = 1ull << 30; put(0, 0, 40, 40); hdr(40, 40, 100); f = F(40, 40, 0, 0, 40, 40);
	CHECK("limit: a smaller pair fits and is counted with the old surface", draw(&f, &o) == DHD_DREW && LC.used == one + 2ull * dhw_stride(40) * 40 && dhd_live(D) == 3);
	CFIndex rc0 = CFGetRetainCount(last);
	dhd_free(D); D = 0;
	CHECK("limit: free gives all the bytes back", LC.used == 0 && LP.used == 0);
	CHECK("free: the surface pair is released on close", CFGetRetainCount(last) == rc0 - 1);
	setup(64, 64, DH_PIX_BGRA_LE, DH_ALPHA_PREMUL, one + 1, 0);
	put(0, 0, 64, 64); hdr(64, 64, 100); f = F(64, 64, 0, 0, 64, 64);
	CHECK("limit: a pair that can never fit is refused and nothing stays counted", draw(&f, &o) == DHD_LIMIT && nho == 0 && LC.used == 0 && LP.used == 0 && dhd_live(D) == 0);
	LC.cap = LP.cap = 1ull << 30;
	CHECK("limit: the damage kept pending is drawn once it fits", draw(NULL, &o) == DHD_DREW && diff(last, 64, 64, DH_PIX_BGRA_LE, DH_ALPHA_PREMUL) == 0);
	// A shrinking window at a full cap transfers its reclaimed reservation into the smaller pair, so a competitor cannot starve it.
	uint64_t big = (uint64_t)dhw_stride(128) * 128, sml = (uint64_t)dhw_stride(32) * 32;
	setup(128, 128, DH_PIX_BGRA_LE, DH_ALPHA_PREMUL, 3 * big, 0);
	put(0, 0, 128, 128); hdr(128, 128, 100); f = F(128, 128, 0, 0, 128, 128); draw(&f, &o); on_screen();
	put(0, 0, 128, 128); hdr(128, 128, 100); f = F(128, 128, 0, 0, 128, 128); draw(&f, &o); on_screen();
	draw(NULL, &o); // idle transitions the older 128x128 surface from S_RETIRED to S_FREE so resize() reclaims it
	__atomic_store_n(&LC.used, 3 * big, __ATOMIC_RELAXED); __atomic_store_n(&LP.used, 3 * big, __ATOMIC_RELAXED); // pretend competitor holds the third slot
	steal_cap = 0; steal_on_rel = 1;
	put(0, 0, 32, 32); hdr(32, 32, 100); f = F(32, 32, 0, 0, 32, 32);
	int shr = draw(&f, &o);
	uint64_t want_used = 2 * big + 2 * sml; // competitor's slot + S_SCREEN(128) + new pair(32)
	int held_ok = shr == DHD_DREW && steal_cap == 0 && LP.used == want_used && LC.used == want_used;
	__atomic_fetch_sub(&LP.used, big, __ATOMIC_RELAXED); __atomic_fetch_sub(&LC.used, big, __ATOMIC_RELAXED);
	dhd_free(D); D = 0;
	CHECK("limit: a shrinking window keeps its reclaimed bytes until the smaller pair is reserved", held_ok && LC.used == 0 && LP.used == 0);
}

static uint32_t ref_crc(const uint8_t *b, size_t st, uint32_t w, uint32_t h) {
	uint32_t c = ~0u;
	for (uint32_t j = 0; j < h; j++) for (size_t i = 0; i < (size_t)w * 4; i++) { c ^= b[j * st + i]; for (int k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1; }
	return ~c;
}
static void test_crc(void) {
	dhd_result o; dhw_frame f = F(1, 1, 0, 0, 1, 1); cur = "crc";
	setup(4, 4, DH_PIX_BGRA_LE, DH_ALPHA_PREMUL, 1ull << 30, 1);
	memcpy(rpx(0, 0), "1234", 4); hdr(1, 1, 100);
	CHECK("crc: CRC-32 of the bytes 1234 is 9BE3E0A3", draw(&f, &o) == DHD_DREW && o.crc == 0x9BE3E0A3u);
	setup(70, 33, DH_PIX_ARGB_BE, DH_ALPHA_OPAQUE_X, 1ull << 30, 1); put(0, 0, 70, 33); hdr(70, 33, 100); f = F(70, 33, 0, 0, 70, 33);
	int ok = draw(&f, &o) == DHD_DREW; IOSurfaceLock(last, kIOSurfaceLockReadOnly, NULL);
	uint32_t rc = ref_crc(IOSurfaceGetBaseAddress(last), IOSurfaceGetBytesPerRow(last), 70, 33); IOSurfaceUnlock(last, kIOSurfaceLockReadOnly, NULL);
	CHECK("crc: the result is the CRC of the finished surface, padding left out", ok && o.crc == rc && rc == dhd_surface_crc(last, 70, 33));
}

// 1,000 presents through the real publish function: same size, new size, new scale, merged presents, surfaces not put on screen in time.
static void test_random(void) {
	enum { N = 200 };
	uint32_t *g = malloc((size_t)N * N * 4), cw = 0, ch = 0, cs = 100; int drew = 0, bad = 0, first_bad = -1;
	static const dhw_wait W = { 1000, NULL, NULL };
	cur = "random"; seed = 7; setup(N, N, DH_PIX_ARGB_BE, DH_ALPHA_OPAQUE_X, 1ull << 30, 0); clk_step = 1000000000ull;
	for (int it = 0; it < 1000; it++) {
		if (rnd() % 4) on_screen();
		for (int k = 1 + rnd() % 2; k > 0; k--) {
			uint32_t w = cw, h = ch, sc = cs; dh_rect rc[3]; uint32_t n = rnd() % 4;
			if (!cw || rnd() % 6 == 0) { w = 1 + rnd() % N; h = 1 + rnd() % N; n = 0; }
			if (rnd() % 20 == 0) { sc = 50 + rnd() % 351; }
			if (w != cw || h != ch || sc != cs) n = 0;
			if (n == 0) for (size_t i = 0; i < (size_t)w * h; i++) g[i] = rnd();
			for (uint32_t i = 0; i < n; i++) {
				rc[i].x = rnd() % w; rc[i].y = rnd() % h; rc[i].w = 1 + rnd() % (w - rc[i].x); rc[i].h = 1 + rnd() % (h - rc[i].y);
				for (int j = rc[i].y; j < rc[i].y + rc[i].h; j++) for (int x = rc[i].x; x < rc[i].x + rc[i].w; x++) g[(size_t)j * w + x] = rnd();
			}
			dh_present_desc pd = { w, h, w, sc, 0 };
			if (dhw_publish(R, N, N, &pd, g, w * h * 4, rc, n, 0, &W) != DH_OK) { bad++; continue; }
			cw = w; ch = h; cs = sc;
		}
		dhw_frame f; int st = dhw_take(R, N, N, &f); dhd_result o; int before = nho;
		if (draw(st == DHW_TAKEN ? &f : NULL, &o) == DHD_DREW) { drew++; if (diff(last, R->w, R->h, DH_PIX_ARGB_BE, DH_ALPHA_OPAQUE_X) != 0 && first_bad < 0) first_bad = it; }
		else if (nho != before) bad++;
	}
	on_screen(); dhd_result o;
	while (draw(NULL, &o) == DHD_DREW) { on_screen(); if (diff(last, R->w, R->h, DH_PIX_ARGB_BE, DH_ALPHA_OPAQUE_X) != 0 && first_bad < 0) first_bad = 1000; }
	CHECK("random: every surface drawn equals the region's pixels", drew > 300 && first_bad < 0 && bad == 0);
	free(g);
}

// One thread presents one colour per frame as fast as it can; every surface drawn must have one colour.
static atomic_int stop; static uint32_t T_N = 64;
static void *presenter(void *a) {
	(void)a; uint32_t *img = malloc((size_t)T_N * T_N * 4); static const dhw_wait W = { 1u << 28, NULL, NULL };
	for (uint32_t c = 1; !atomic_load(&stop); c++) {
		for (size_t i = 0; i < (size_t)T_N * T_N; i++) img[i] = c * 0x01010101u;
		dh_present_desc pd = { T_N, T_N, T_N, 100, 0 };
		dhw_publish(R, T_N, T_N, &pd, img, T_N * T_N * 4, 0, 0, 0, &W);
		sched_yield();
	}
	free(img); return 0;
}
static int uniform(IOSurfaceRef s) {
	IOSurfaceLock(s, kIOSurfaceLockReadOnly, NULL); const uint8_t *b = IOSurfaceGetBaseAddress(s); int ok = 1;
	for (uint32_t y = 0; y < T_N && ok; y++) for (uint32_t x = 0; x < T_N; x++) if (memcmp(b + y * IOSurfaceGetBytesPerRow(s) + x * 4, b, 4)) { ok = 0; break; }
	IOSurfaceUnlock(s, kIOSurfaceLockReadOnly, NULL); return ok;
}
static void test_threads(void) {
	cur = "threads"; setup(T_N, T_N, DH_PIX_BGRA_LE, DH_ALPHA_PREMUL, 1ull << 30, 0);
	pthread_t t; atomic_store(&stop, 0); pthread_create(&t, 0, presenter, 0);
	int drew = 0, torn = 0;
	for (int it = 0; it < 400000 && drew < 300; it++) {
		on_screen(); dhw_frame f; dhd_result o; int st = dhw_take(R, T_N, T_N, &f);
		if (draw(st == DHW_TAKEN ? &f : NULL, &o) == DHD_DREW) { drew++; if (!uniform(last)) torn++; }
		sched_yield();
	}
	atomic_store(&stop, 1); pthread_join(t, 0);
	CHECK("threads: every surface drawn while the guest presents has one colour", drew >= 300 && torn == 0);
}

// A guest thread writes random header fields, the lock word and (without ThreadSanitizer) pixels while the provider draws.
#ifndef __has_feature
#define __has_feature(x) 0
#endif
#if defined(__SANITIZE_THREAD__) || __has_feature(thread_sanitizer)
#define SCRIBBLE_PIXELS 0
#else
#define SCRIBBLE_PIXELS 1
#endif
static uint32_t hval(uint32_t *s) {
	*s = *s * 1664525u + 1013904223u; uint32_t r = *s >> 8;
	switch (r % 7) { case 0: return 0; case 1: return 1; case 2: return r % 300; case 3: return 200; case 4: return 201; case 5: return 0xFFFFFFFFu; default: return r * 2654435761u; }
}
static atomic_int quiet_req, quiet_ack;
static void *scribbler(void *a) {
	(void)a; uint32_t s = 99; uint32_t *f = &R->w;
	while (!atomic_load(&stop)) {
		if (atomic_load(&quiet_req)) { atomic_store(&quiet_ack, 1); while (atomic_load(&quiet_req) && !atomic_load(&stop)) sched_yield(); atomic_store(&quiet_ack, 0); continue; }
		uint32_t o = hval(&s) % 9; __atomic_store_n(f + o, hval(&s), __ATOMIC_RELAXED); // w h scale_pct present_count x0 y0 x1 y1 notify
		if (hval(&s) % 5 == 0) __atomic_store_n(hval(&s) & 1 ? &R->lock_g : &R->lock_p, hval(&s) % 3, __ATOMIC_RELAXED);
		if (SCRIBBLE_PIXELS) ((uint8_t *)R)[DHW_OFF_PIXELS + hval(&s) % (dhw_stride(200) * 200)] = (uint8_t)hval(&s);
		if (hval(&s) % 16 == 0) sched_yield();
	}
	return 0;
}
static void test_hostile(void) {
	enum { N = 200 };
	static const dhw_wait W = { 20, NULL, NULL };
	cur = "hostile"; seed = 3; setup(N, N, DH_PIX_BGRA_LE, DH_ALPHA_PREMUL, 1ull << 30, 0); clk_step = 1000000000ull;
	uint32_t *g = malloc((size_t)N * N * 4); for (size_t i = 0; i < (size_t)N * N; i++) g[i] = rnd();
	pthread_t t; atomic_store(&stop, 0); pthread_create(&t, 0, scribbler, 0);
	int bad_status = 0, bad_pad = 0, quiet = 0, quiet_drew = 0;
	static const dhw_wait WQ = { 100000, NULL, NULL };
	for (int it = 0; it < 400; it++) {
		int q = it % 4 == 0; // every fourth round the guest is stopped and honest: that draw must succeed, whatever luck the others had
		if (q) { atomic_store(&quiet_req, 1); while (!atomic_load(&quiet_ack)) sched_yield(); __atomic_store_n(&R->lock_g, 0, __ATOMIC_RELAXED); __atomic_store_n(&R->lock_p, 0, __ATOMIC_RELAXED); quiet++; }
		uint32_t w = 1 + rnd() % N, h = 1 + rnd() % N; dh_present_desc pd = { w, h, w, 100, 0 };
		dhw_publish(R, N, N, &pd, g, w * h * 4, 0, 0, 0, q ? &WQ : &W);
		dhw_frame f; int st = dhw_take(R, N, N, &f); dhd_result o; on_screen();
		int rc = draw(st == DHW_TAKEN ? &f : NULL, &o);
		if (rc < DHD_DREW || rc > DHD_ERR || rc == DHD_ERR || rc == DHD_LIMIT) bad_status++;
		if (q && rc == DHD_DREW) quiet_drew++;
		if (rc == DHD_DREW) {
			IOSurfaceLock(last, kIOSurfaceLockReadOnly, NULL); const uint8_t *b = IOSurfaceGetBaseAddress(last); size_t s = IOSurfaceGetBytesPerRow(last);
			for (uint32_t y = 0; y < IOSurfaceGetHeight(last); y++) for (size_t i = IOSurfaceGetWidth(last) * 4; i < s; i++) if (b[y * s + i]) bad_pad++;
			IOSurfaceUnlock(last, kIOSurfaceLockReadOnly, NULL);
		}
		if (q) { atomic_store(&quiet_req, 0); while (atomic_load(&quiet_ack)) sched_yield(); }
	}
	atomic_store(&stop, 1); pthread_join(t, 0); free(g);
	CHECK("hostile: the scribbling guest never makes a draw fail or leave the region", bad_status == 0);
	CHECK("hostile: no surface is handed over larger than the window's maximum", ho_bad == 0);
	CHECK("hostile: every draw in a quiet round succeeds (100 of 100)", quiet == 100 && quiet_drew == 100);
	CHECK("hostile: no byte outside the frame's pixels is written", bad_pad == 0);
}

// ---- surfaces held across resizes, several windows, main stalled or running on another thread ----
typedef struct win { dhw_region *r; dhd *d; IOSurfaceRef last; IOSurfaceRef q[128]; int nq, keep, failn, failskip, lockat; } win;
static uint64_t wo_clk(void *c) { (void)c; static uint64_t n; return __atomic_add_fetch(&n, 1000000000ull, __ATOMIC_RELAXED); } // thread safe: several windows on several threads
static void wo_ho(void *c, IOSurfaceRef s, uint32_t w, uint32_t h, uint32_t sc) {
	(void)w; (void)h; (void)sc; win *x = c;
	if (x->keep && x->nq < 128) x->q[x->nq++] = s; else if (x->last) CFRelease(x->last); // keep: every hand-over waits for wset, as with a slow main
	x->last = s;
	if (dhd_mu_held(x->d)) ho_bad++; // never inside the private lock
}
static int wfail(void *c) { win *x = c; if (x->failskip > 0) { x->failskip--; return 0; } if (x->failn > 0) { x->failn--; return 1; } return 0; }
static uint32_t nwcreate, nwrelease_locked;
static void wtrace(void *c, int ev) { win *x = c; if (ev == DHD_T_TOUCH && x->lockat) __atomic_store_n(&x->r->lock_g, 1u, __ATOMIC_RELEASE); /* the guest takes the lock right after a resize */ if (ev == DHD_T_CREATE) __atomic_fetch_add(&nwcreate, 1, __ATOMIC_RELAXED); if (ev == DHD_T_RELEASE && dhd_mu_held(x->d)) __atomic_fetch_add(&nwrelease_locked, 1, __ATOMIC_RELAXED); }
static win *wnew(uint32_t max, dhd_limit *lc, dhd_limit *lp, uint64_t (*clkfn)(void *)) {
	win *x = calloc(1, sizeof *x); x->r = mkr(max, max);
	dhd_cfg c = { x->r, max, max, DH_PIX_BGRA_LE, DH_ALPHA_PREMUL, lc, lp, { x, wo_ho, clkfn, wtrace }, 0 };
	x->d = dhd_new(&c); dhd_test_fail(x->d, wfail); return x;
}
static void wfree(win *x) { dhd_free(x->d); if (x->keep) for (int i = 0; i < x->nq; i++) CFRelease(x->q[i]); else if (x->last) CFRelease(x->last); free(x); }
static int wpresent(win *x, uint32_t w, uint32_t h) {
	dhd_result o; dhw_frame f = F(w, h, 0, 0, w, h);
	x->r->w = w; x->r->h = h; x->r->scale_pct = 100; x->r->present_count++;
	return dhd_draw(x->d, &f, &o);
}
static uint64_t live_bytes(win *x) { // what the surfaces that exist really take
	uint64_t n = 0;
	for (uint32_t i = 0; i < 4; i++) { IOSurfaceRef s = dhd_peek(x->d, i); if (s) n += IOSurfaceGetBytesPerRow(s) * IOSurfaceGetHeight(s); }
	return n;
}
static void test_stall(void) {
	cur = "stall"; clk_step = 1000000000ull;
	dhd_limit lc = { 1ull << 40, 0 }; win *x = wnew(128, &lc, 0, wo_clk);
	uint32_t maxlive = 0, later = 0; int leak = 0;
	for (int i = 0; i < 60; i++) { // main never runs; the guest alternates two sizes
		if (wpresent(x, 128, 128 - (i % 3)) == DHD_LATER) later++; // three sizes: two pairs fill the window's 4 surfaces
		uint32_t n = dhd_live(x->d); if (n > maxlive) maxlive = n;
		if (lc.used != live_bytes(x)) leak++;
	}
	CHECK("stall: main never runs, alternating sizes: at most 4 surfaces live", maxlive == 4 && later > 20);
	CHECK("stall: the counted bytes are those of the surfaces that exist", leak == 0 && lc.used <= 4ull * dhw_stride(128) * 128);
	int drew = 0;
	for (int i = 0; i < 20; i++) { if (x->last) dhd_contents_set(x->d, x->last); drew += wpresent(x, 128, 128 - (i & 1)) == DHD_DREW; }
	CHECK("stall: the window recovers when main runs again", drew == 20 && dhd_live(x->d) <= 4);
	wfree(x);
	CHECK("stall: closing gives every byte back", lc.used == 0);
}
static void test_windows(void) {
	cur = "windows"; clk_step = 1000000000ull;
	uint64_t unit = (uint64_t)dhw_stride(64) * 64; dhd_limit lp = { 20 * unit, 0 }; win *w[8]; int over = 0, ok = 0;
	for (int i = 0; i < 8; i++) w[i] = wnew(64, 0, &lp, wo_clk);
	for (int r = 0; r < 40; r++) for (int i = 0; i < 8; i++) { wpresent(w[i], 64, 64 - ((r + i) & 1)); if (lp.used > lp.cap) over++; }
	uint64_t sum = 0; for (int i = 0; i < 8; i++) sum += live_bytes(w[i]);
	CHECK("windows: 8 windows with main stalled never pass the provider limit", over == 0 && sum == lp.used);
	for (int i = 0; i < 8; i++) if (w[i]->last) dhd_contents_set(w[i]->d, w[i]->last);
	for (int r = 0; r < 6; r++) for (int i = 0; i < 8; i++) { if (w[i]->last) dhd_contents_set(w[i]->d, w[i]->last); wpresent(w[i], 64, 64 - ((r + i) & 1)); if (lp.used > lp.cap) over++; }
	for (int i = 0; i < 8; i++) ok += w[i]->last != NULL && wpresent(w[i], 64, 64 - (i & 1)) != DHD_LIMIT;
	CHECK("windows: every window recovers once main runs again", over == 0 && ok == 8);
	for (int i = 0; i < 8; i++) wfree(w[i]);
	CHECK("windows: closing all gives every byte back", lp.used == 0);
}
static void test_backoff(void) {
	cur = "backoff"; clk_step = 0; clk = 1000000000ull;
	dhd_limit lc = { 1ull << 40, 0 }; win *x = wnew(64, &lc, 0, on_clk); uint32_t want[4] = { 8, 16, 32, 32 }, got[4] = { 0 }; int k = 0, st, early = 0;
	for (int i = 0; i < 2; i++) { early += wpresent(x, 64, 64 - i) != DHD_DREW; dhd_contents_set(x->d, x->last); }
	for (int i = 2; k < 4 && i < 40; i++) { // the third resize in a row waits, and each wait is longer
		dhd_result o; dhw_frame f = F(64, 64 - (i & 1), 0, 0, 64, 64 - (i & 1)); x->r->h = 64 - (i & 1); x->r->present_count++;
		st = dhd_draw(x->d, &f, &o);
		if (st == DHD_LATER && o.retry_ms >= 8) { got[k++] = o.retry_ms; clk += (uint64_t)o.retry_ms * 1000000ull; st = dhd_draw(x->d, NULL, &o); }
		if (st == DHD_DREW) dhd_contents_set(x->d, x->last);
	}
	CHECK("backoff: a guest that only resizes waits 8, 16, 32 and 32 ms between new pairs", early == 0 && !memcmp(got, want, sizeof got));
	dhd_result o; dhw_frame f = F(64, 64, 0, 0, 1, 1); x->r->present_count++;
	CHECK("backoff: a draw at an unchanged size ends the wait", dhd_draw(x->d, &f, &o) == DHD_DREW && wpresent(x, 64, 62) == DHD_DREW);
	wfree(x);
}

// Main on another thread sets contents while the draw queue resizes: the lock rule, for ThreadSanitizer.
static struct { pthread_mutex_t m; IOSurfaceRef q[64]; int n; } MQ = { PTHREAD_MUTEX_INITIALIZER, { 0 }, 0 };
static void mq_ho(void *c, IOSurfaceRef s, uint32_t w, uint32_t h, uint32_t sc) {
	(void)c; (void)w; (void)h; (void)sc; pthread_mutex_lock(&MQ.m);
	if (MQ.n < 64) MQ.q[MQ.n++] = s; else CFRelease(s);
	pthread_mutex_unlock(&MQ.m);
}
static dhd *MD;
static void *main_thread(void *a) {
	(void)a;
	while (!atomic_load(&stop)) {
		IOSurfaceRef s = 0; pthread_mutex_lock(&MQ.m); if (MQ.n) s = MQ.q[--MQ.n]; pthread_mutex_unlock(&MQ.m);
		if (s) { dhd_contents_set(MD, s); CFRelease(s); } else sched_yield();
	}
	return 0;
}
static void test_main_thread(void) {
	cur = "main thread"; clk_step = 1000000000ull;
	dhw_region *r = mkr(64, 64); dhd_limit lc = { 1ull << 40, 0 };
	dhd_cfg c = { r, 64, 64, DH_PIX_BGRA_LE, DH_ALPHA_PREMUL, &lc, 0, { 0, mq_ho, on_clk, 0 }, 0 }; MD = dhd_new(&c);
	pthread_t t; atomic_store(&stop, 0); pthread_create(&t, 0, main_thread, 0);
	int drew = 0; uint32_t maxlive = 0; dhd_result o;
	for (int i = 0; drew < 400; i++) { // main is another thread: wait for it, whatever the load
		uint32_t w = 64, h = 64 - ((i / 3) & 1); dhw_frame f = F(w, h, 0, 0, w, h); r->w = w; r->h = h; r->scale_pct = 100; r->present_count++;
		int s_ = dhd_draw(MD, &f, &o); drew += s_ == DHD_DREW; if (s_ != DHD_DREW) sched_yield(); uint32_t n = dhd_live(MD); if (n > maxlive) maxlive = n;
	}
	atomic_store(&stop, 1); pthread_join(t, 0);
	CHECK("main thread: contents set from a second thread during resizes (400 draws, at most 4 live)", drew >= 400 && maxlive <= 4);
	dhd_free(MD); for (int i = 0; i < MQ.n; i++) CFRelease(MQ.q[i]); MQ.n = 0;
	CHECK("main thread: closing gives every byte back", lc.used == 0);
}
static dhd_limit SH = { 6ull * 256 * 64, 0 }; static atomic_int over_seen;
static void *cycler(void *a) {
	uint32_t sd = (uint32_t)(uintptr_t)a;
	for (int i = 0; i < 300; i++) {
		win *x = wnew(64, 0, &SH, wo_clk); wpresent(x, 64, 64 - (int)(hval(&sd) % 3)); if (__atomic_load_n(&SH.used, __ATOMIC_RELAXED) > SH.cap) atomic_store(&over_seen, 1); wfree(x);
	}
	return 0;
}
static void test_counter(void) {
	cur = "counter"; clk_step = 1000000000ull; pthread_t a, b;
	pthread_create(&a, 0, cycler, (void *)1); pthread_create(&b, 0, cycler, (void *)2); pthread_join(a, 0); pthread_join(b, 0);
	CHECK("counter: two threads creating and closing windows on one limit end at 0 and never pass it", SH.used == 0 && !atomic_load(&over_seen));
}
static uint64_t blocks(void) { malloc_statistics_t st; malloc_zone_statistics(NULL, &st); return st.blocks_in_use; }
static void test_leak(void) { // blocks in use after 5 spans of 200 window lifetimes; other threads add noise, a leak adds to every span
	cur = "leak"; clk_step = 1000000000ull; uint64_t one = (uint64_t)dhw_stride(64) * 64; int64_t at[6] = { 0 };
	for (int i = 0; i < 1200; i++) {
		if (i >= 200 && (i - 200) % 200 == 0) at[(i - 200) / 200] = (int64_t)blocks();
		dhd_limit lc = { 1ull << 30, 0 }, tight = { one + one / 2, 0 }; win *x = wnew(64, &lc, 0, wo_clk), *y = wnew(64, &tight, 0, wo_clk);
		wpresent(x, 64, 64); dhd_contents_set(x->d, x->last); wpresent(x, 64, 63); wpresent(y, 64, 64); // the second: a pair that does not fit
		win *z = wnew(64, &lc, 0, wo_clk); z->failskip = 1; z->failn = 1; wpresent(z, 64, 64); // the second surface of a pair fails: the first is given back
		wfree(x); wfree(y); wfree(z);
	}
	at[5] = (int64_t)blocks(); int64_t least = at[1] - at[0];
	for (int i = 1; i < 5; i++) if (at[i + 1] - at[i] < least) least = at[i + 1] - at[i];
#if defined(__SANITIZE_ADDRESS__) || __has_feature(address_sanitizer)
	least = 0; // the sanitizer's allocator does not report blocks in use
#endif
	int translated = 0; size_t tl = sizeof translated; sysctlbyname("sysctl.proc_translated", &translated, &tl, 0, 0);
	if (translated == 1) least = 0; // Rosetta's translator allocates all the time; the native run checks this
	CHECK("leak: 1,000 windows created, resized, refused and closed leave no blocks behind", least < 100);
}
static void test_misc(void) {
	dhd_result o; dhw_frame f = F(64, 64, 0, 0, 64, 64); cur = "misc";
	setup(64, 64, DH_PIX_BGRA_LE, DH_ALPHA_PREMUL, 1ull << 30, 0); each_chk = dhw_stride(64) * 64; ncreate = create_unc = 0; check_res = 1; nonres = 0;
	put(0, 0, 64, 64); hdr(64, 64, 150); draw(&f, &o); check_res = 0;
	CHECK("a surface is counted before it is created", ncreate == 2 && create_unc == 0);
	CHECK("new surfaces are resident before the region lock is taken", nonres == 0);
	CHECK("the handed-over scale is the region's", ho_sc == 150 && o.scale_pct == 150);
	CHECK("the surface is handed over after the region lock was released", ho_locked == 0 && nho == 1);
	on_screen(); put(0, 0, 64, 64); hdr(64, 64, 100); draw(&f, &o); on_screen(); poke_sc = 77; hdr(64, 64, 150); put(0, 0, 64, 64);
	draw(&f, &o);
	CHECK("a scale changed after it was read is not read again", ho_sc == 150);
	CHECK("the crc is not computed unless asked", o.crc == 0);
	// only the damage is copied: a pixel changed outside it stays as it was in the surface
	on_screen(); hdr(64, 64, 100); draw(&f, &o); on_screen();
	for (int i = 0; i < 2; i++) { put(5, 5, 1, 1); hdr(64, 64, 100); dhw_frame s = F(64, 64, 5, 5, 6, 6); draw(&s, &o); on_screen(); } // both surfaces in step
	uint8_t old[4]; want(0, 0, DH_PIX_BGRA_LE, DH_ALPHA_PREMUL, old); uint32_t v = 0xFEFDFCFBu; memcpy(rpx(0, 0), &v, 4); put(30, 30, 1, 1); hdr(64, 64, 100);
	dhw_frame g = F(64, 64, 30, 30, 31, 31); int st = draw(&g, &o); uint8_t *b; IOSurfaceLock(last, kIOSurfaceLockReadOnly, NULL); b = IOSurfaceGetBaseAddress(last);
	uint8_t e[4]; want(30, 30, DH_PIX_BGRA_LE, DH_ALPHA_PREMUL, e);
	CHECK("only the damaged box is copied", st == DHD_DREW && !memcmp(b, old, 4) && !memcmp(b + 30 * IOSurfaceGetBytesPerRow(last) + 120, e, 4));
	IOSurfaceUnlock(last, kIOSurfaceLockReadOnly, NULL);
	setup(64, 64, DH_PIX_BGRA_LE, DH_ALPHA_PREMUL, 1ull << 30, 1); put(0, 0, 64, 64); hdr(64, 64, 100); draw(&f, &o);
	CHECK("crc: computed when asked", o.crc != 0);
	on_screen(); put(0, 0, 64, 64); hdr(64, 64, 100); R->lock_g = 1; clk_calls = 0; clk_step = 100000;
	int st2 = draw(&f, &o);
	CHECK("a held lock: the spin lasts about 2 ms", st2 == DHD_BUSY && clk_calls >= 18 && clk_calls <= 24);
	R->lock_g = 0; clk_step = 500000;
}

// ---- progress: a window recovers when memory or main frees up, with nothing created on a refused retry ----
static void wset(win *x, int i) { dhd_contents_set(x->d, x->q[i]); }
static void wdrain(win *x) { for (int i = 0; i < x->nq; i++) { dhd_contents_set(x->d, x->q[i]); CFRelease(x->q[i]); } x->nq = 0; }
static void wset_all(win *x) { if (x->keep) for (int i = 0; i < x->nq; i++) wset(x, i); else if (x->last) dhd_contents_set(x->d, x->last); }
static int wretry(win *x, int n, int *tries) { // the caller's retry: dhd_draw(NULL) again and again (the clock is far ahead)
	dhd_result o; int st = DHD_LATER;
	for (*tries = 0; *tries < n; ) { st = dhd_draw(x->d, NULL, &o); (*tries)++; if (st == DHD_DREW) break; }
	return st;
}
static int count_size(win *x, uint32_t w, uint32_t h) { int n = 0; for (uint32_t i = 0; i < 4; i++) { IOSurfaceRef s = dhd_peek(x->d, i); n += s && IOSurfaceGetWidth(s) == w && IOSurfaceGetHeight(s) == h; } return n; }
static uint64_t tclk = 1000000000000ull; // a clock the test sets
static uint64_t ctl_clk(void *c) { (void)c; return __atomic_load_n(&tclk, __ATOMIC_RELAXED); }
#define IDLE_RETRY 16
// a window on one surface of 100x100 with memory for the second: the other window that held it is closed
static win *single(dhd_limit *lp) {
	uint64_t a = (uint64_t)dhw_stride(64) * 64, ex = (uint64_t)dhw_stride(100) * 100; *lp = (dhd_limit){ 4 * a + ex, 0 };
	win *y = wnew(128, 0, lp, ctl_clk), *x = wnew(128, 0, lp, ctl_clk); y->keep = x->keep = 1;
	wpresent(y, 64, 64); wset_all(y); wpresent(y, 64, 64); wset_all(y); wpresent(x, 64, 64); wset_all(x); wpresent(x, 64, 64); wset_all(x);
	wpresent(x, 100, 100); wset_all(x); wfree(y); return x;
}
// the caller's six timed retries after an ERR that carries a retry time: each creates exactly once; fills the retry time of each answer
static int retries6(win *x, uint32_t seq[6]) {
	dhd_result o; int ok = 1;
	for (int i = 0; i < 6; i++) { tclk += 100000000000ull; uint32_t c = nwcreate; int s = dhd_draw(x->d, NULL, &o); seq[i] = o.retry_ms; ok &= s == DHD_ERR && nwcreate == c + 1; }
	return ok;
}
static void test_progress(void) {
	cur = "progress"; clk_step = 1000000000ull; int tries;
	uint64_t a = (uint64_t)dhw_stride(64) * 64; dhd_limit lc = { 1ull << 40, 0 };
	win *x = wnew(128, &lc, 0, wo_clk); x->keep = 1; // main lags: nothing is set until wset
	wpresent(x, 64, 64); wset(x, 0); wpresent(x, 64, 64); wpresent(x, 80, 80); wpresent(x, 100, 100); wpresent(x, 80, 80);
	for (int i = 1; i < x->nq; i++) wset(x, i);
	int st = wretry(x, 1000, &tries);
	CHECK("progress: going back to a size whose surfaces were let go draws within 5 retries", st == DHD_DREW && tries <= 5);
	wfree(x);
	x = wnew(64, 0, 0, wo_clk); x->keep = 1; wpresent(x, 64, 64); wpresent(x, 64, 64); // both surfaces handed over, main stalled
	uint32_t ms[5] = { 0 }, wantms[5] = { 8, 16, 32, 64, 64 };
	for (int i = 0; i < 5; i++) { dhd_result o; dhw_frame f = F(64, 64, 0, 0, 64, 64); x->r->present_count++; dhd_draw(x->d, &f, &o); ms[i] = o.status == DHD_LATER ? o.retry_ms : 0; }
	CHECK("progress: the retry time of a stalled window grows 8, 16, 32, 64, 64 ms", !memcmp(ms, wantms, sizeof ms));
	wfree(x);
	uint64_t bytes = 0; dhd_limit lp = { 5 * a / 2, 0 }; x = wnew(128, 0, &lp, wo_clk); x->keep = 1;
	wpresent(x, 64, 64); wset(x, 0); wpresent(x, 64, 64); wset(x, 1); wset_all(x);
	uint32_t c0 = nwcreate; st = wpresent(x, 64, 63); // the new pair does not fit beside the old one: it starts on one surface
	CHECK("progress: a pair that does not fit starts on one surface", st == DHD_DREW && lp.used <= lp.cap && dhd_live(x->d) >= 2);
	int later = 0; for (int i = 0; i < 6; i++) { wset_all(x); later += wpresent(x, 64, 63) == DHD_LATER; }
	CHECK("progress: main running again, the window gets its second surface and draws on", count_size(x, 64, 63) == 2 && wpresent(x, 64, 63) != DHD_LIMIT && lp.used <= lp.cap);
	wfree(x); (void)bytes; (void)later; (void)c0;
	lp = (dhd_limit){ 2 * a, 0 }; x = wnew(128, 0, &lp, wo_clk); // main idle, the cap is one pair
	wpresent(x, 64, 64); wset_all(x); st = wpresent(x, 64, 63); c0 = nwcreate; int st2 = wretry(x, 1000, &tries);
	CHECK("progress: a refused retry creates and throws away nothing", nwcreate - c0 <= 1 && (st == DHD_DREW || st == DHD_LATER) && st2 != DHD_ERR);
	wfree(x);
	// four windows fill the limit; one resizes. Its surface on screen stays counted, so it first makes one surface, then the second.
	uint64_t u = (uint64_t)dhw_stride(128) * 128; lp = (dhd_limit){ 8 * u, 0 }; win *w[5];
	for (int i = 0; i < 4; i++) { w[i] = wnew(128, 0, &lp, wo_clk); wpresent(w[i], 128, 128); wset_all(w[i]); wpresent(w[i], 128, 128); wset_all(w[i]); }
	st = wpresent(w[0], 128, 120); wset_all(w[0]);
	int ok = st == DHD_DREW; for (int i = 0; i < 6; i++) { wset_all(w[0]); ok += wpresent(w[0], 128, 120) == DHD_DREW; }
	CHECK("progress: a window at a full limit resizes through one surface (4 windows, limit 8 surfaces)", ok >= 6 && lp.used <= lp.cap && dhd_live(w[0]->d) == 2);
	w[4] = wnew(128, 0, &lp, wo_clk);
	CHECK("progress: a window holding nothing while others hold the limit gets LIMIT", wpresent(w[4], 128, 128) == DHD_LIMIT);
	wfree(w[1]);
	CHECK("progress: it draws after another window closes", wretry(w[4], 1, &tries) == DHD_DREW || wpresent(w[4], 128, 128) == DHD_DREW);
	for (int i = 0; i < 5; i++) if (i != 1) wfree(w[i]);
	CHECK("progress: closing all gives every byte back", lp.used == 0);
	// the caller's rule for LIMIT: retry when the counted bytes of the shared limit went down. Nothing is created while the limit refuses.
	{
		uint64_t ex = (uint64_t)dhw_stride(100) * 100; lp = (dhd_limit){ 4 * a + ex, 0 };
		win *y = wnew(128, 0, &lp, wo_clk); y->keep = 1; x = wnew(128, 0, &lp, wo_clk); x->keep = 1;
		wpresent(y, 64, 64); wset_all(y); wpresent(y, 64, 64); wset_all(y); wpresent(x, 64, 64); wset_all(x); wpresent(x, 64, 64); wset_all(x);
		c0 = nwcreate; st = wpresent(x, 100, 100); wset_all(x); // one surface fits beside the old pair, a pair does not
		CHECK("progress: a pair that does not fit makes only the surface that fits", st == DHD_DREW && nwcreate - c0 == 1);
		int lim = 0; for (int i = 0; i < 6; i++) { wset_all(x); c0 = nwcreate; int s = wpresent(x, 100, 100); lim += s == DHD_LIMIT; if (s == DHD_LIMIT && nwcreate != c0) lim = -100; }
		CHECK("progress: a window on one surface with no room for a second answers LIMIT, and creates nothing", lim >= 4);
		uint64_t before = __atomic_load_n(&lp.used, __ATOMIC_RELAXED);
		wpresent(y, 16, 16); wset_all(y); wpresent(y, 16, 16); // another window shrinks: no close, but the counted bytes go down
		CHECK("progress: a shrinking window gives bytes back, seen in the limit's used field", __atomic_load_n(&lp.used, __ATOMIC_RELAXED) < before);
		CHECK("progress: the retry after that draws", wpresent(x, 100, 100) == DHD_DREW || wretry(x, 5, &tries) == DHD_DREW);
		wfree(x); wfree(y);
		lp = (dhd_limit){ a, 0 }; x = wnew(128, 0, &lp, wo_clk); c0 = nwcreate;
		int s1 = wpresent(x, 64, 64), s2 = wpresent(x, 64, 64);
		CHECK("progress: a window that cannot fit answers LIMIT and creates and counts nothing", s1 == DHD_LIMIT && s2 == DHD_LIMIT && nwcreate == c0 && lp.used == 0);
		wfree(x);
	}
	// an idle window gives its retired bytes back without a present; another window at LIMIT then draws
	{
		uint64_t ex = (uint64_t)dhw_stride(100) * 100; lp = (dhd_limit){ 4 * a + ex, 0 };
		win *y = wnew(128, 0, &lp, wo_clk); y->keep = 1; x = wnew(128, 0, &lp, wo_clk); x->keep = 1;
		wpresent(y, 64, 64); wset_all(y); wpresent(y, 64, 64); wset_all(y); wpresent(x, 64, 64); wset_all(x); wpresent(x, 64, 64); wset_all(x);
		wpresent(x, 100, 100); wset_all(x); wpresent(x, 100, 100); wset_all(x);
		uint64_t before = __atomic_load_n(&lp.used, __ATOMIC_RELAXED);
		wpresent(y, 16, 16); wset_all(y); // y shrinks and then is idle: its old pair is retired
		dhd_result o; int n = 0, idle_ok = 1;
		do { int s = dhd_draw(y->d, NULL, &o); idle_ok &= s == DHD_IDLE; n++; } while (o.retry_ms && n < 6);
		CHECK("progress: an idle window gives back the bytes of its retired surfaces without a present", idle_ok && n <= 6 && lp.used < before && dhd_live(y->d) <= 2);
		CHECK("progress: another window at LIMIT then draws", wpresent(x, 100, 100) == DHD_DREW || wretry(x, 5, &tries) == DHD_DREW);
		wfree(x); wfree(y);
	}
	// the second surface keeps failing in IOSurface: ERR after 3 in a row when nothing can be drawn, timed retries that create once each
	{
		dhd_result o; x = single(&lp); x->failn = 100000; uint64_t t0 = tclk;
		int s[3]; for (int i = 0; i < 3; i++) { tclk += 1000000ull; s[i] = wpresent(x, 100, 100); }
		CHECK("progress: the second surface failing 3 times in a row gives ERR when nothing can be drawn", s[0] == DHD_LATER && s[1] == DHD_LATER && s[2] == DHD_ERR);
		st = dhd_draw(x->d, NULL, &o);
		CHECK("progress: that ERR carries a retry time of 1000 ms", st == DHD_ERR && o.retry_ms >= 990 && o.retry_ms <= 1000);
		c0 = nwcreate; tclk += 500000000ull; st = dhd_draw(x->d, NULL, &o);
		CHECK("progress: a retry that is not due creates nothing", st == DHD_ERR && nwcreate == c0);
		uint32_t seq[6] = { 0 }, want[6] = { 2000, 4000, 8000, 16000, 32000, 0 }; int made_ok = retries6(x, seq);
		CHECK("progress: six timed retries, each creates once and doubles the time", made_ok && !memcmp(seq, want, sizeof seq));
		c0 = nwcreate; tclk += 100000000000ull; st = dhd_draw(x->d, NULL, &o);
		CHECK("progress: after the sixth only a present tries again", st == DHD_ERR && o.retry_ms == 0 && nwcreate == c0);
		st = wpresent(x, 100, 100); dhd_draw(x->d, NULL, &o); // still failing: the present gives the whole set of tries again
		uint32_t seq2[6] = { 0 }; int again = st == DHD_ERR && o.retry_ms >= 990 && retries6(x, seq2);
		CHECK("progress: a present gives the whole set of six tries again", again && !memcmp(seq2, want, sizeof seq2));
		x->failn = 0; st = wpresent(x, 100, 100); wset_all(x);
		CHECK("progress: a present tries again, and the window draws on when it works", (st == DHD_DREW || wretry(x, 5, &tries) == DHD_DREW) && dhd_live(x->d) == 2);
		wfree(x); (void)t0;
		x = single(&lp); x->failn = 100000; for (int i = 0; i < 3; i++) { tclk += 1000000ull; wpresent(x, 100, 100); }
		x->failn = 0; tclk += 1100000000ull; int nh = x->nq; st = wretry(x, 5, &tries);
		CHECK("progress: IOSurface works again, no present: the pending frame appears", st == DHD_DREW && x->nq > nh);
		wfree(x);
		x = single(&lp); x->failn = 100000; for (int i = 0; i < 3; i++) { tclk += 1000000ull; wpresent(x, 100, 100); } // ERR, a retry is waiting
		x->failn = 0; tclk += 100000000000ull; st = wpresent(x, 96, 96); wset_all(x); // resized between two tries
		int old0 = count_size(x, 100, 100); c0 = nwcreate; tclk += 100000000000ull; st2 = dhd_draw(x->d, NULL, &o); wset_all(x);
		CHECK("progress: a window resized between two tries creates nothing for the old size", (st == DHD_DREW || st == DHD_LATER) && st2 != DHD_ERR && count_size(x, 100, 100) <= old0 && nwcreate - c0 <= 1);
		wfree(x);
		x = single(&lp); x->failn = 100000; for (int i = 0; i < 3; i++) { tclk += 1000000ull; wpresent(x, 100, 100); }
		wfree(x); // freed with a retry waiting: the caller stops its timer first, nothing is created or counted afterwards
		CHECK("progress: a window freed with a retry waiting gives every byte back", lp.used == 0);
		x = single(&lp); x->failn = 100000; for (int i = 0; i < 2; i++) { tclk += 1000000ull; wpresent(x, 100, 100); } // two failures
		x->failn = 1; tclk += 100000000000ull; st = wpresent(x, 96, 96); wset_all(x); dhd_draw(x->d, NULL, &o); int one = count_size(x, 96, 96) == 1; // the idle call frees the old surface, so memory is there for the second // a size change: a single start again (a pair does not fit beside the old surface)
		x->failn = 100000; int s2[2]; for (int i = 0; i < 2; i++) { tclk += 1000000ull; s2[i] = wpresent(x, 96, 96); }
		CHECK("progress: the failure count starts again with a size change", st == DHD_DREW && one && s2[0] == DHD_LATER && s2[1] == DHD_LATER);
		wfree(x);
	}
	// the resize makes one surface and the second attempt finds the lock taken (BUSY); the second surface then fails three times with BUSY; when the lock is free the
	// free surface, never drawn into, is drawn into: no ERR while a surface is free
	{
		dhd_result o; uint64_t a2 = (uint64_t)dhw_stride(64) * 64, ex = (uint64_t)dhw_stride(100) * 100; lp = (dhd_limit){ 4 * a2 + ex, 0 };
		win *y = wnew(128, 0, &lp, wo_clk), *z = wnew(128, 0, &lp, wo_clk); y->keep = z->keep = 1;
		wpresent(y, 64, 64); wset_all(y); wpresent(y, 64, 64); wset_all(y); wpresent(z, 64, 64); wset_all(z); wpresent(z, 64, 64); wset_all(z);
		z->lockat = 1; st = wpresent(z, 100, 100); z->lockat = 0; // one surface is made, then BUSY
		wfree(y); z->failn = 100000; int busy = st == DHD_BUSY && count_size(z, 100, 100) == 1;
		for (int i = 0; i < 4; i++) { st = dhd_draw(z->d, NULL, &o); busy &= st == DHD_BUSY; }
		__atomic_store_n(&z->r->lock_g, 0u, __ATOMIC_RELEASE); __atomic_store_n(&z->r->lock_p, 0u, __ATOMIC_RELEASE); int nh2 = z->nq; st = dhd_draw(z->d, NULL, &o);
		CHECK("progress: a free surface is drawn into after the second surface failed while the lock was taken, no ERR", busy && st == DHD_DREW && z->nq == nh2 + 1);
		wfree(z);
	}
	// the failures end in ERR, the timed retry draws (two surfaces), main sets the new one while the older is still in use, then the last frame comes:
	// LATER and drawn one retry later, not ERR with no retry time (the failure count must have started again with the success)
	{
		dhd_result o; x = single(&lp); x->failn = 100000;
		for (int i = 0; i < 3; i++) { tclk += 1000000ull; wpresent(x, 100, 100); } // ERR: the count is 3
		x->failn = 0; tclk += 1100000000ull; int nh3 = x->nq; st = dhd_draw(x->d, NULL, &o); // the timed retry makes the second surface and draws
		int drew = st == DHD_DREW && x->nq == nh3 + 1 && dhd_live(x->d) >= 2;
		IOSurfaceRef old = x->q[x->nq - 2]; IOSurfaceIncrementUseCount(old); dhd_contents_set(x->d, x->q[x->nq - 1]); // main sets it; the older is in use for a while
		tclk += 1000000ull; st = wpresent(x, 100, 100);
		CHECK("progress: the last frame after a timed retry that drew is LATER, not ERR, and is drawn one retry later", drew && st == DHD_LATER && (IOSurfaceDecrementUseCount(old), wretry(x, 10, &tries) == DHD_DREW));
		wfree(x);
	}
	// an idle call: retired surfaces in use stay counted, the surface on screen is not drawn into, a surface that came back into use is not drawn into
	{
		dhd_result o; dhd_limit lu = { 1ull << 40, 0 };
		x = wnew(64, &lu, 0, wo_clk); x->keep = 1;
		wpresent(x, 64, 64); wset(x, 0); wpresent(x, 64, 64); wset(x, 1); dhd_draw(x->d, NULL, &o); // idle: the first surface is free now
		IOSurfaceIncrementUseCount(x->q[0]); int nq0 = x->nq; st = wpresent(x, 64, 64);
		CHECK("progress: a surface that came back into use after an idle call is not drawn into", st == DHD_LATER && x->nq == nq0);
		IOSurfaceDecrementUseCount(x->q[0]); st = wpresent(x, 64, 64);
		CHECK("progress: and it is drawn into when it is not in use again", st == DHD_DREW && x->nq == nq0 + 1);
		wfree(x);
		x = wnew(64, &lu, 0, wo_clk); x->keep = 1; wpresent(x, 64, 64); wset(x, 0); wpresent(x, 64, 64); dhd_draw(x->d, NULL, &o); nq0 = x->nq; st = wpresent(x, 64, 64);
		CHECK("progress: an idle call does not let the surface on screen be drawn into", st == DHD_LATER && x->nq == nq0);
		wfree(x);
		x = wnew(128, &lu, 0, wo_clk); x->keep = 1; wpresent(x, 64, 64); wset(x, 0); wpresent(x, 64, 64); wset(x, 1); dhd_draw(x->d, NULL, &o); // the first is free now
		IOSurfaceIncrementUseCount(x->q[0]); wpresent(x, 32, 32);
		CHECK("progress: a surface freed by an idle call that is in use again is not let go by a resize", dhd_live(x->d) == 4 && lu.used == live_bytes(x));
		wset(x, 2); st = dhd_draw(x->d, NULL, &o); // the new surface is on screen; the old one of 64x64 is free by an earlier idle call, of another size, and in use
		CHECK("progress: an idle call that still holds a surface of an old size in use says when to call again", st == DHD_IDLE && o.retry_ms == IDLE_RETRY && dhd_live(x->d) == 3);
		IOSurfaceDecrementUseCount(x->q[0]); st = dhd_draw(x->d, NULL, &o);
		CHECK("progress: and lets it go, with no retry time, when it is not in use any more", st == DHD_IDLE && o.retry_ms == 0 && dhd_live(x->d) == 2 && lu.used == live_bytes(x)); wfree(x);
		x = wnew(128, &lu, 0, wo_clk); x->keep = 1; wpresent(x, 64, 64); wset(x, 0); wpresent(x, 64, 64); wset(x, 1);
		IOSurfaceIncrementUseCount(x->q[0]); wpresent(x, 32, 32); wset(x, 2); // the old pair is retired, one of them still in use
		int n1 = 0, idle_ok = 1; do { st = dhd_draw(x->d, NULL, &o); idle_ok &= st == DHD_IDLE; n1++; } while (o.retry_ms == IDLE_RETRY && n1 < 3);
		CHECK("progress: an idle call keeps a retired surface that is in use counted, and says when to call again", idle_ok && o.retry_ms == IDLE_RETRY && dhd_live(x->d) == 3 && lu.used == live_bytes(x));
		IOSurfaceDecrementUseCount(x->q[0]); st = dhd_draw(x->d, NULL, &o);
		CHECK("progress: and lets it go, with no retry time, when it is not in use", st == DHD_IDLE && o.retry_ms == 0 && dhd_live(x->d) == 2 && lu.used == live_bytes(x));
		wfree(x);
	}
	// a creation that fails leaves no size without surfaces and no bytes counted
	lc = (dhd_limit){ 1ull << 40, 0 }; x = wnew(128, &lc, 0, wo_clk); x->keep = 1;
	wpresent(x, 64, 64); wset_all(x); wpresent(x, 64, 64); wset_all(x);
	x->failn = 1; st = wpresent(x, 80, 80);
	CHECK("progress: a failed creation is ERR and leaves the counted bytes as they were", st == DHD_ERR && lc.used == live_bytes(x));
	wset_all(x);
	CHECK("progress: the window draws again after a failed creation, at the new size and the old one", wretry(x, 5, &tries) == DHD_DREW && wpresent(x, 64, 64) != DHD_ERR);
	wfree(x);
	// a random walk over sizes, slow main and injected failures; afterwards every window draws again
	lp = (dhd_limit){ 12 * a, 0 }; seed = 5; int bad = 0, drew_after = 0; uint32_t sz[4][2] = { { 64, 64 }, { 64, 62 }, { 64, 60 }, { 48, 48 } };
	for (int i = 0; i < 4; i++) { w[i] = wnew(64, 0, &lp, wo_clk); w[i]->keep = 1; }
	for (int s = 0; s < 600; s++) {
		win *y = w[rnd() % 4]; uint32_t k = rnd() % 4;
		if (rnd() % 2) wdrain(y); // main runs and takes what was handed over
		y->failn = rnd() % 10 == 0;
		wpresent(y, sz[k][0], sz[k][1]);
		uint64_t sum = 0; for (int i = 0; i < 4; i++) { sum += live_bytes(w[i]); if (dhd_live(w[i]->d) > 4) bad++; }
		if (lp.used != sum || lp.used > lp.cap) bad++;
	}
	for (int i = 0; i < 4; i++) { w[i]->failn = 0; wdrain(w[i]); }
	for (int i = 0; i < 4; i++) { int r = DHD_LATER; for (int n = 0; n < 8 && r != DHD_DREW; n++) { wdrain(w[i]); r = wpresent(w[i], 64, 64 - (int)(i & 1)); } drew_after += r == DHD_DREW; }
	CHECK("progress: random walk, counted bytes always equal the surfaces that exist and stay under the limit", bad == 0);
	CHECK("progress: random walk, once the pressure ends every window draws again within 8 presents", drew_after == 4);
	for (int i = 0; i < 4; i++) wfree(w[i]);
	CHECK("progress: random walk, closing gives every byte back and no private lock was held in a callback or a release", lp.used == 0 && ho_bad == 0 && nwrelease_locked == 0);
}

static uint64_t tnow(void) { return clock_gettime_nsec_np(CLOCK_MONOTONIC_RAW); }
static uint64_t t_lock, t_hold;
static void on_trace2(void *ctx, int ev) { on_trace(ctx, ev); if (ev == DHD_T_LOCKED) t_lock = tnow(); }
static void on_ho2(void *ctx, IOSurfaceRef s, uint32_t w, uint32_t h, uint32_t sc) { t_hold = tnow() - t_lock; on_ho(ctx, s, w, h, sc); }
// Reported, never asserted: the time of whole-frame and damage draws, and how long the region lock is held by the first and the later ones.
static void bench(uint32_t w, uint32_t h, uint32_t dw, uint32_t dh, const char *what) {
	setup(w, h, DH_PIX_ARGB_BE, DH_ALPHA_OPAQUE_X, 1ull << 34, 0);
	dhd_cfg c = { R, w, h, DH_PIX_ARGB_BE, DH_ALPHA_OPAQUE_X, &LC, &LP, { 0, on_ho2, on_clk, on_trace2 }, 0 };
	dhd_free(D); D = dhd_new(&c);
	memset(rpx(0, 0), 0x55, (size_t)dhw_stride(w) * h); hdr(w, h, 100); dhw_frame f = F(w, h, 0, 0, w, h); dhd_result o;
	uint64_t t0 = tnow(); draw(&f, &o); uint64_t first = tnow() - t0, hold1 = t_hold; on_screen();
	uint64_t best = ~0ull, hold = 0, hs[20]; f = F(w, h, 0, 0, dw, dh);
	for (int i = 0; i < 20; i++) {
		hdr(w, h, 100); t0 = tnow(); draw(&f, &o); uint64_t d = tnow() - t0; if (d < best) { best = d; hold = t_hold; } hs[i] = t_hold; on_screen();
	}
	for (int i = 1; i < 20; i++) for (int j = i; j > 0 && hs[j] < hs[j - 1]; j--) { uint64_t x = hs[j]; hs[j] = hs[j - 1]; hs[j - 1] = x; }
	printf("info %s: first draw %.2f ms (lock held %.2f ms), %ux%u draw best of 20 %.3f ms (lock held %.3f ms, median %.3f ms)\n", what, first / 1e6, hold1 / 1e6, dw, dh, best / 1e6, hold / 1e6, hs[10] / 1e6);
}

int main(void) {
	signal(SIGSEGV, on_segv); signal(SIGBUS, on_segv);
	test_basic(); test_damage(); test_owner(); test_order(); test_lock(); test_bad(); test_changed(); test_limit(); test_crc(); test_random(); test_threads(); test_hostile(); test_stall(); test_windows(); test_backoff(); test_main_thread(); test_counter(); test_leak(); test_misc(); test_progress();
	if (getenv("DH_BENCH")) { cur = "bench"; bench(1440, 900, 1440, 900, "1440x900 whole frame"); bench(1440, 900, 64, 64, "1440x900 window"); bench(4096, 4096, 4096, 4096, "4096x4096 whole frame"); }
	if (D) dhd_free(D);
	printf("draw_test: %s\n", fails ? "FAILED" : "ok");
	return fails ? 1 : 0;
}
