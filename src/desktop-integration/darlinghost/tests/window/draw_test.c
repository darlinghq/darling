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
#include <sys/mman.h>
#include <unistd.h>
#include "dh_draw.h"

static int fails;
static const char *cur = "(no case)";
#define CHECK(name, cond) do { if (cond) printf("ok   %s\n", name); else { printf("FAIL %s\n", name); fails++; } } while (0)

static dhw_region *R; static uint32_t MW, MH;
static dhd *D; static dhd_limit LC, LP;
static IOSurfaceRef last; static int nho; static uint32_t ho_w, ho_h, ho_bad;
static uint64_t clk, clk_calls, clk_step = 500000;
static int touch_seen, touch_locked, flip_left; static uint32_t flip_w[4], flip_h[4];

static void on_ho(void *ctx, IOSurfaceRef s, uint32_t w, uint32_t h, uint32_t sc) {
	(void)ctx; (void)sc;
	if (w < 1 || w > MW || h < 1 || h > MH) ho_bad++;
	if (last) CFRelease(last);
	last = s; nho++; ho_w = w; ho_h = h;
}
static uint64_t on_clk(void *ctx) { (void)ctx; clk_calls++; return clk += clk_step; }
static void on_trace(void *ctx, int ev) {
	(void)ctx;
	if (ev == DHD_T_TOUCH) { // the guest presents a new size while the new surfaces are made
		touch_seen++; if (R->lock == DHW_LOCK_PROVIDER) touch_locked++;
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
	last = 0; nho = 0; touch_seen = touch_locked = 0; clk_calls = 0; flip_left = 0;
	MW = mw; MH = mh; R = mkr(mw, mh);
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
	CHECK("the region lock is free after a draw", R->lock == DHW_LOCK_FREE);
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
	CHECK("a size change makes new surfaces and counts them", LC.used == 2ull * dhw_stride(40) * 30 && LP.used == LC.used);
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

static void test_lock(void) {
	dhd_result o; dhw_frame f = F(64, 64, 0, 0, 64, 64);
	cur = "lock"; setup(64, 64, DH_PIX_BGRA_LE, DH_ALPHA_PREMUL, 1ull << 30, 0);
	put(0, 0, 64, 64); hdr(64, 64, 100); R->lock = DHW_LOCK_GUEST; clk_calls = 0;
	CHECK("a held lock: one spin of at most 2 ms, then busy with a 1 ms retry", draw(&f, &o) == DHD_BUSY && o.retry_ms == 1 && clk_calls >= 2 && clk_calls <= 8);
	clk_calls = 0;
	CHECK("after a failure there is no spin", draw(NULL, &o) == DHD_BUSY && clk_calls == 0);
	R->lock = DHW_LOCK_FREE;
	CHECK("the lock free again: the pending damage is drawn", draw(NULL, &o) == DHD_DREW);
	on_screen(); put(0, 0, 64, 64); hdr(64, 64, 100); f = F(64, 64, 0, 0, 64, 64); R->lock = DHW_LOCK_GUEST; clk_calls = 0;
	CHECK("after a success the spin is back", draw(&f, &o) == DHD_BUSY && clk_calls >= 2);
	R->lock = DHW_LOCK_FREE;
	cur = "restart"; setup(64, 64, DH_PIX_BGRA_LE, DH_ALPHA_PREMUL, 1ull << 30, 0);
	put(0, 0, 64, 64); hdr(64, 64, 100); f = F(64, 64, 0, 0, 64, 64);
	flip_left = 2; flip_w[1] = 50; flip_h[1] = 40; flip_w[0] = 30; flip_h[0] = 20; // first 50x40, then 30x20, each while the new surfaces were made
	CHECK("a size that changes twice: no more than one restart, left to the retry", draw(&f, &o) == DHD_LATER && o.retry_ms == 8 && nho == 0 && touch_seen == 2);
	put(0, 0, 30, 20);
	CHECK("the retry draws at the last size", draw(NULL, &o) == DHD_DREW && o.w == 30 && o.h == 20 && diff(last, 30, 20, DH_PIX_BGRA_LE, DH_ALPHA_PREMUL) == 0);
}

static void test_bad(void) {
	dhd_result o; dhw_frame f = F(64, 64, 0, 0, 64, 64); const char *nm[6] = { "w 0", "w above max", "h 0", "h above max", "scale 49", "scale 401" };
	uint32_t vw[6] = { 0, 65, 64, 64, 64, 64 }, vh[6] = { 64, 64, 0, 65, 64, 64 }, vs[6] = { 100, 100, 100, 100, 49, 401 };
	setup(64, 64, DH_PIX_BGRA_LE, DH_ALPHA_PREMUL, 1ull << 30, 0);
	for (int i = 0; i < 6; i++) {
		char n[80]; snprintf(n, sizeof n, "bad frame: %s is skipped and the lock released", nm[i]); cur = "bad frame";
		put(0, 0, 64, 64); hdr(vw[i], vh[i], vs[i]);
		CHECK(n, draw(&f, &o) == DHD_BAD && nho == 0 && R->lock == DHW_LOCK_FREE);
	}
	put(0, 0, 64, 64); hdr(64, 64, 100);
	CHECK("a valid frame after bad ones draws", draw(&f, &o) == DHD_DREW && nho == 1);
	dhw_frame h = F(64, 64, 0, 0, 5000, 5000); cur = "hostile box"; on_screen(); put(0, 0, 64, 64); hdr(64, 64, 100);
	CHECK("a box far past the frame is clipped", draw(&h, &o) == DHD_DREW && diff(last, 64, 64, DH_PIX_BGRA_LE, DH_ALPHA_PREMUL) == 0);
	dhw_frame h2 = F(64, 64, 10, 10, 5, 5); dhw_frame h3 = F(64, 64, 0xFFFFFFF0u, 0, 0xFFFFFFFFu, 64); on_screen(); hdr(64, 64, 100);
	CHECK("an empty or inverted box draws nothing", draw(&h2, &o) == DHD_IDLE && draw(&h3, &o) == DHD_IDLE);
}

static void test_limit(void) {
	dhd_result o; dhw_frame f = F(64, 64, 0, 0, 64, 64); uint64_t pair = 2ull * dhw_stride(64) * 64;
	cur = "limit"; setup(128, 128, DH_PIX_BGRA_LE, DH_ALPHA_PREMUL, pair, 0);
	put(0, 0, 64, 64); hdr(64, 64, 100); draw(&f, &o);
	CHECK("limit: a pair of surfaces is counted for the connection and the provider", LC.used == pair && LP.used == pair);
	on_screen(); hdr(64, 64, 100); put(0, 0, 64, 64); hdr(128, 64, 100); f = F(128, 64, 0, 0, 128, 64);
	CHECK("limit: a larger pair is refused, nothing is redrawn, the old bytes are given back", draw(&f, &o) == DHD_LIMIT && nho == 1 && LC.used == 0 && LP.used == 0);
	LP.cap = 1; LC.cap = 1ull << 30;
	CHECK("limit: a provider refusal gives back the connection's share", draw(&f, &o) == DHD_LIMIT && LC.used == 0);
	LP.cap = 1ull << 30; put(0, 0, 40, 40); hdr(40, 40, 100); f = F(40, 40, 0, 0, 40, 40);
	CHECK("limit: a smaller pair fits and is counted", draw(&f, &o) == DHD_DREW && LC.used == 2ull * dhw_stride(40) * 40);
	dhd_free(D); D = 0;
	CHECK("limit: free gives all the bytes back", LC.used == 0 && LP.used == 0);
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

int main(void) {
	signal(SIGSEGV, on_segv); signal(SIGBUS, on_segv);
	test_basic(); test_damage(); test_owner(); test_lock(); test_bad(); test_limit(); test_crc();
	if (D) dhd_free(D);
	printf("draw_test: %s\n", fails ? "FAILED" : "ok");
	return fails ? 1 : 0;
}
