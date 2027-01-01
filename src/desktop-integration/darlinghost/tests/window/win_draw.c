// SPDX-License-Identifier: GPL-3.0-only
// win_draw: the window kind with the real draw engine behind the seam (dh_window_draw.c, dh_draw.c): a frame is drawn, a draw or a retry is
// in flight at close. Same output rules as win_test.c.
#include "win_helpers.h"
#include <sys/mman.h>
#include "dh_draw.h"
#include "dh_window_draw.h"

static uint32_t crc32_of(const uint8_t *p, size_t n) {
	uint32_t c = 0xFFFFFFFFu;
	for (size_t i = 0; i < n; i++) { c ^= p[i]; for (int k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1; }
	return ~c;
}
static uint32_t pix[256 * 256];
static void fill(uint32_t w, uint32_t h, uint32_t seed) { for (uint32_t i = 0; i < w * h; i++) pix[i] = 0xFF000000u | (seed * 2654435761u + i * 40503u); }
static uint32_t want_crc(uint32_t w, uint32_t h) { return crc32_of((const uint8_t *)pix, (size_t)w * h * 4); }
static int32_t put(G *g, uint32_t w, uint32_t h, const dh_rect *r, uint32_t n) {
	dh_present_desc d = { w, h, w, 100, 0 }; dhw_wait wt = { 1000000, NULL, NULL };
	int32_t st = dhw_publish(g->reg, g->max_w, g->max_h, &d, pix, sizeof pix, r, n, 0, &wt);
	dh_bell_ring(g->pbell); return st;
}
static int drawn_ge(void *a) { return dh_window_draw_get().count >= *(uint32_t *)a; }
static int busy_ge(void *a) { return dh_window_draw_get().busy >= *(uint32_t *)a; }
static int limit_ge(void *a) { return dh_window_draw_get().limit >= *(uint32_t *)a; }

static dispatch_semaphore_t entered, gate; static atomic_int hook_mode; static dhw_region *hook_reg;
static void hook(int ev) {
	int m = atomic_load(&hook_mode);
	if (m == 1 && ev == DHD_T_LOCKED && atomic_exchange(&hook_mode, 0)) { dispatch_semaphore_signal(entered); dispatch_semaphore_wait(gate, DISPATCH_TIME_FOREVER); }
	if (m == 2 && ev == DHD_T_TOUCH && atomic_exchange(&hook_mode, 0)) { dhw_lock_try(hook_reg, DHW_LOCK_GUEST); dispatch_semaphore_signal(entered); } // someone else takes the lock
}

// The seam called directly, with no window: its answers (return code and retry time) can be read one by one. The hooks are test-build only.
static IOSurfaceRef held[16]; static int nheld;
static void on_handed(IOSurfaceRef s) { if (nheld < 16) { CFRetain(s); IOSurfaceIncrementUseCount(s); held[nheld++] = s; } } // every handed-over surface looks in use
static atomic_int fail_on;
static int failing(void *c) { (void)c; return atomic_load(&fail_on); }
static void release_held(void) { for (int i = 0; i < nheld; i++) { IOSurfaceDecrementUseCount(held[i]); CFRelease(held[i]); } nheld = 0; }
static int seam_frame(const dhw_seam *sm, void *ctx, dhw_region *r, int fresh, uint32_t *ms) { // one present and the take, then the seam's call
	dh_present_desc d = { 32, 16, 32, 100, 0 }; dhw_wait wt = { 1000000, NULL, NULL }; dhw_frame f;
	if (fresh) { dhw_publish(r, 64, 64, &d, pix, sizeof pix, NULL, 0, 0, &wt); dhw_take(r, 64, 64, &f); }
	return sm->frame(ctx, fresh ? &f : NULL, ms);
}
static void test_seam_direct(void) {
	const dhw_seam *sm = &dh_window_draw_seam; void *ctx = NULL; uint32_t ms = 0; int rc;
	size_t bytes = dhw_region_bytes(64, 64);
	dhw_region *r = mmap(NULL, bytes, PROT_READ | PROT_WRITE, MAP_ANON | MAP_PRIVATE, -1, 0);
	dhw_seam_cfg c = { r, 64, 64, DH_PIX_BGRA_LE, DH_ALPHA_PREMUL, 1, NULL, NULL, .offscreen = 1 };
	dh_window_draw_handed = on_handed; dh_window_draw_fail = failing; atomic_store(&fail_on, 0);

	// IDLE: the engine says 16 while a retired surface is still in use; the caller doubles it, 16 to 512, and stops after 6 tries.
	sm->open(&c, &ctx); fill(32, 16, 50);
	rc = seam_frame(sm, ctx, r, 1, &ms);
	CHECK("seam: a first frame is drawn and nothing is retired", rc == DHW_DRAW_DONE);
	fill(32, 16, 51); ms = 0; rc = seam_frame(sm, ctx, r, 1, &ms);
	uint32_t seq[6] = { rc == DHW_DRAW_RETRY ? ms : 0 }; int ok = rc == DHW_DRAW_RETRY;
	for (int k = 1; k < 6; k++) { ms = 0; rc = seam_frame(sm, ctx, r, 0, &ms); ok &= rc == DHW_DRAW_RETRY; seq[k] = ms; }
	CHECK("seam: IDLE retries double, 16 32 64 128 256 512 ms", ok && seq[0] == 16 && seq[1] == 32 && seq[2] == 64 && seq[3] == 128 && seq[4] == 256 && seq[5] == 512);
	ms = 0; rc = seam_frame(sm, ctx, r, 0, &ms);
	CHECK("seam: IDLE stops after 6 tries", rc == DHW_DRAW_DONE);
	sm->close(ctx); release_held();

	// ERR without a retry time (the first surface cannot be made): nothing is retried, only a present tries again, and it draws.
	atomic_store(&fail_on, 1); sm->open(&c, &ctx); fill(32, 16, 52); ms = 0;
	rc = seam_frame(sm, ctx, r, 1, &ms); int rc2 = seam_frame(sm, ctx, r, 0, &ms);
	CHECK("seam: ERR with no retry time waits for the next present", rc == DHW_DRAW_DONE && rc2 == DHW_DRAW_DONE);
	atomic_store(&fail_on, 0); fill(32, 16, 53); uint32_t n0 = dh_window_draw_get().count; rc = seam_frame(sm, ctx, r, 1, &ms);
	CHECK("seam: the next present draws after an ERR", dh_window_draw_get().count > n0);
	sm->close(ctx); release_held();
	dh_window_draw_handed = NULL; dh_window_draw_fail = NULL; munmap(r, bytes);
}

int main(void) {
	entered = dispatch_semaphore_create(0); gate = dispatch_semaphore_create(0);
	dhw_set_seam(&dh_window_draw_seam); dh_window_draw_hook = hook; dh_window_draw_crc = 1;
	G w; gopen(&w, 1, FOFF, 0, wb(64, 48, 64, 48)); uint32_t n = dh_window_draw_get().count + 1;
	fill(32, 16, 1); put(&w, 32, 16, NULL, 0); wait_until(drawn_ge, &n, 30000);
	dh_window_draw_last l = dh_window_draw_get();
	CHECK("draw: a frame is drawn at its size, with the CRC of its pixels", l.count >= n && l.w == 32 && l.h == 16 && l.crc == want_crc(32, 16));
	static uint32_t ref[32 * 16]; dh_rect r = { 8, 4, 8, 4 }; n = l.count + 1;
	fill(32, 16, 1); memcpy(ref, pix, sizeof ref); fill(32, 16, 2); // the region holds seed 1; the present brings seed 2, but only inside the rect
	for (uint32_t y = 4; y < 8; y++) for (uint32_t x = 8; x < 16; x++) ref[y * 32 + x] = pix[y * 32 + x];
	put(&w, 32, 16, &r, 1); wait_until(drawn_ge, &n, 30000); l = dh_window_draw_get();
	CHECK("draw: a present with a rect changes only the rect", l.count >= n && l.crc == crc32_of((const uint8_t *)ref, sizeof ref));
	fill(16, 16, 3); n = l.count + 1; put(&w, 16, 16, NULL, 0); wait_until(drawn_ge, &n, 30000); l = dh_window_draw_get();
	CHECK("draw: a new size is drawn whole at the new size", l.count >= n && l.w == 16 && l.h == 16 && l.crc == want_crc(16, 16));
	gclose(&w, 1);

	// A draw in flight at close: the window closes after it, not under it.
	gopen(&w, 1, FOFF, 0, wb(64, 48, 64, 48)); n = dh_window_draw_get().count + 1; int cl0 = mc_closed();
	atomic_store(&hook_mode, 1); fill(16, 16, 4); put(&w, 16, 16, NULL, 0);
	dispatch_semaphore_wait(entered, DISPATCH_TIME_FOREVER);
	mc_close(w.ch); usleep(20000);
	CHECK("draw: close with a draw in flight does not complete under it", mc_closed() == cl0 && dh_window_draw_get().count < n);
	dispatch_semaphore_signal(gate); int rc = mc_wait_closed(w.ch, 30000); w.ch = NULL;
	CHECK("draw: the draw finished, then the window closed once", rc == 0 && dh_window_draw_get().count >= n && mc_closed() == cl0 + 1 && mc_violations() == 0);
	gclose(&w, 1);

	// Somebody else holds the lock during the draw: the engine says busy, the window retries, and the frame is drawn once it is free.
	gopen(&w, 1, FOFF, 0, wb(64, 48, 64, 48)); hook_reg = w.reg; n = dh_window_draw_get().count + 1; uint32_t b0 = dh_window_draw_get().busy + 1;
	atomic_store(&hook_mode, 2); fill(16, 16, 5); put(&w, 16, 16, NULL, 0);
	dispatch_semaphore_wait(entered, DISPATCH_TIME_FOREVER);
	CHECK("draw: a lock held by another is reported busy", wait_until(busy_ge, &b0, 30000));
	uint32_t b5 = b0 + 4; wait_until(busy_ge, &b5, 30000); // 1, 2, 4, 8, 16 ms: the engine says 1 each time, the window doubles
	CHECK("draw: BUSY retries double, 1 2 4 8 16 ms", dh_window_draw_get().busy_ms_max >= 16);
	dhw_unlock(w.reg, DHW_LOCK_GUEST); wait_until(drawn_ge, &n, 30000); l = dh_window_draw_get();
	CHECK("draw: released with no doorbell, the retry draws the frame", l.count >= n && l.crc == want_crc(16, 16));
	gclose(&w, 1);

	// A retry pending at close.
	gopen(&w, 1, FOFF, 0, wb(64, 48, 64, 48)); hook_reg = w.reg; b0 = dh_window_draw_get().busy + 1; cl0 = mc_closed();
	atomic_store(&hook_mode, 2); fill(16, 16, 6); put(&w, 16, 16, NULL, 0);
	dispatch_semaphore_wait(entered, DISPATCH_TIME_FOREVER); wait_until(busy_ge, &b0, 30000);
	mc_close(w.ch); rc = mc_wait_closed(w.ch, 30000); w.ch = NULL;
	CHECK("draw: close with a retry pending closes once and the timer lets go", rc == 0 && mc_closed() == cl0 + 1 && mc_violations() == 0);
	dhw_unlock(w.reg, DHW_LOCK_GUEST); gclose(&w, 1);

	test_seam_direct();

	// One idle call follows each hand-over (the caller's rule for dhd_contents_set), on the draw queue, once.
	{ dh_window_draw_last i0 = dh_window_draw_get();
	  gopen(&w, 1, FOFF, 0, wb(64, 48, 64, 48));
	  for (uint32_t k = 1; k <= 3; k++) { fill(32, 16, 10 + k); n = dh_window_draw_get().count + 1; put(&w, 32, 16, NULL, 0); wait_until(drawn_ge, &n, 30000); }
	  gclose(&w, 1); // the window closes after its last frame call, so the counts are final
	  dh_window_draw_last i1 = dh_window_draw_get();
	  CHECK("draw: one idle call follows each hand-over", i1.count - i0.count >= 3 && i1.idle_first - i0.idle_first == i1.count - i0.count); }

	// The limits: window A holds two surfaces of 256x256, window B gets one and then no second: LIMIT. It draws again, with no new present,
	// when A closes (how 0, the provider's limit, two connections), when A shrinks and lets its big surfaces go (how 1), and when A closes on the
	// same connection under the connection's limit (how 2). Each limit is three surfaces, the other one is large.
	for (int how = 0; how < 3; how++) {
		const uint64_t S3 = 3ull * 256 * 256 * 4;
		dh_window_draw_set_caps(how == 2 ? 1ull << 30 : S3, how == 2 ? S3 : 1ull << 30);
		G a, b; gopen(&a, 1, FOFF, 0, wb(256, 256, 256, 256));
		for (uint32_t k = 1; k <= 2; k++) { fill(256, 256, 20 + k); n = dh_window_draw_get().count + 1; put(&a, 256, 256, NULL, 0); wait_until(drawn_ge, &n, 30000); }
		gopen(&b, how == 2 ? 1 : 2, FOFF, 0, wb(256, 256, 256, 256)); uint32_t l0 = dh_window_draw_get().limit + 1;
		uint32_t bcrc = 0;
		for (uint32_t k = 1; k <= 2; k++) { fill(256, 256, 30 + k); bcrc = want_crc(256, 256); put(&b, 256, 256, NULL, 0); if (k == 1) usleep(20000); }
		int at_limit = wait_until(limit_ge, &l0, 30000); n = dh_window_draw_get().count + 1;
		if (how != 1) { gclose(&a, 1); } else { fill(64, 64, 40); put(&a, 64, 64, NULL, 0); n++; } // the shrink is a draw of its own
		int woke = wait_until(drawn_ge, &n, 30000);
		int good = at_limit && woke && dh_window_draw_get().crc == bcrc;
		if (how == 0) CHECK("draw: a window at LIMIT draws when another window closes", good);
		else if (how == 1) CHECK("draw: a window at LIMIT draws when another window shrinks", good);
		else CHECK("draw: a window over its connection's limit draws when its connection's other window closes", good);
		gclose(&b, 1); if (how == 1) gclose(&a, 1);
		dh_window_draw_set_caps(1ull << 30, 512ull << 20);
	}

	int ok = 1; cl0 = mc_closed();
	for (int i = 0; i < 200; i++) {
		gopen(&w, 1, FOFF, 0, wb(64, 48, 64, 48)); fill(16 + i % 16, 16, (uint32_t)i); put(&w, 16 + i % 16, 16, NULL, 0);
		if (i % 2) usleep(500);
		if (gclose(&w, 1)) ok = 0;
	}
	CHECK("draw: 200 windows opened, drawn to and closed, at any moment of the draw", ok && mc_closed() == cl0 + 200 && mc_violations() == 0 && stat_of("win_open") == 0 && stat_of("win_closing") == 0);
	fails += win_proc_finish(); // the helper process of gopen must have ended with exit 0
	return fails ? 1 : 0;
}
