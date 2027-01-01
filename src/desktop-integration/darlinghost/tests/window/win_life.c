// SPDX-License-Identifier: GPL-3.0-only
// win_life: the lifetime of a window object and the load on its event path: a draw, a retry or a flush running at close, 20,000 events
// through a ring that is nearly always full, and 1,000 open and close cycles. Same output rules as win_test.c.
#include "win_helpers.h"

static struct {
	atomic_int opens, frames, nil_frames, closes, bad, returned, in_frame, block, retry_left, retry_ms, off_queue; atomic_ullong fake_ns, draw_cost;
	int32_t open_fail; dhw_seam_cfg cfg; dhw_frame last;
	dispatch_semaphore_t entered, gate;
} S;
static int32_t s_open(const dhw_seam_cfg *c, void **ctx) {
	if (S.open_fail) return S.open_fail;
	atomic_fetch_add(&S.opens, 1); S.cfg = *c; *ctx = &S; return DH_OK;
}
static int s_frame(void *ctx, const dhw_frame *f, uint32_t *ms) {
	if (ctx != &S) atomic_fetch_add(&S.bad, 1);
	atomic_fetch_add(&S.frames, 1); atomic_store(&S.in_frame, 1); atomic_fetch_add(&S.fake_ns, atomic_load(&S.draw_cost));
	if (f) S.last = *f; else atomic_fetch_add(&S.nil_frames, 1);
	if (atomic_exchange(&S.block, 0)) { dispatch_semaphore_signal(S.entered); dispatch_semaphore_wait(S.gate, DISPATCH_TIME_FOREVER); }
	atomic_store(&S.in_frame, 0); atomic_store(&S.returned, 1);
	if (atomic_load(&S.retry_left) > 0) { atomic_fetch_sub(&S.retry_left, 1); *ms = (uint32_t)atomic_load(&S.retry_ms); return DHW_DRAW_RETRY; }
	return DHW_DRAW_DONE;
}
static void s_close(void *ctx) {
	atomic_fetch_add(&S.closes, 1);
	if (strcmp(dispatch_queue_get_label(DISPATCH_CURRENT_QUEUE_LABEL), "dh-window")) atomic_fetch_add(&S.off_queue, 1); // the final close is the window's own work
	if (ctx != &S || atomic_load(&S.in_frame)) atomic_fetch_add(&S.bad, 1); // never while a draw runs
}
static const dhw_seam seam = { .open = s_open, .frame = s_frame, .close = s_close };
static void seam_reset(void) { S.entered = dispatch_semaphore_create(0); S.gate = dispatch_semaphore_create(0); atomic_store(&S.opens, 0); atomic_store(&S.frames, 0); atomic_store(&S.nil_frames, 0); atomic_store(&S.closes, 0); atomic_store(&S.off_queue, 0); atomic_store(&S.bad, 0); atomic_store(&S.returned, 0); atomic_store(&S.block, 0); atomic_store(&S.retry_left, 0); atomic_store(&S.retry_ms, 1); S.open_fail = 0; }
static int frames_ge(void *a) { return atomic_load(&S.frames) >= *(int *)a; }
static int nil_ge1(void *a) { (void)a; return atomic_load(&S.nil_frames) >= 1; }

static void test_seam(void) {
	uint32_t p0 = nports(); seam_reset(); dhw_set_seam(&seam);
	G q; gopen(&q, 1, FOFF, 0, qb());
	CHECK("seam: a queue has no drawing", atomic_load(&S.opens) == 0); gclose(&q, 1);
	G w; gopen(&w, 1, FOFF, 0, wb(64, 48, 64, 48));
	CHECK("seam: open gets the region, the maximum, the order and the alpha", atomic_load(&S.opens) == 1 && S.cfg.r && S.cfg.max_w == 64 && S.cfg.max_h == 48 && S.cfg.order == DH_PIX_BGRA_LE && S.cfg.alpha == DH_ALPHA_PREMUL);
	atomic_store(&S.retry_left, 1); present(&w, 32, 16, 0); int one = 1; wait_until(frames_ge, &one, 30000);
	CHECK("seam: an accepted frame is drawn with its size, count and damage", atomic_load(&S.frames) >= 1 && S.last.w == 32 && S.last.h == 16 && S.last.count == 1 && S.last.x1 == 32 && S.last.y1 == 16);
	CHECK("seam: a draw that says retry is called again with no frame", wait_until(nil_ge1, NULL, 30000));
	// The seam wants to be called again in 20 s. A present right after that draw comes too soon for the next one and has no later doorbell: it waits for the
	// gap between two draws, not for the seam's time, and the seam's own call is still not made.
	int n0 = atomic_load(&S.nil_frames), f1 = atomic_load(&S.frames); atomic_store(&S.retry_ms, 20000); atomic_store(&S.retry_left, 2);
	present(&w, 32, 16, 0); int two = f1 + 1; wait_until(frames_ge, &two, 30000); present(&w, 16, 16, 0); two = f1 + 2;
	CHECK("seam: a present does not wait for a later retry of the seam", wait_until(frames_ge, &two, 5000) && atomic_load(&S.nil_frames) == n0);
	atomic_store(&S.retry_ms, 1); atomic_store(&S.retry_left, 0);
	atomic_store(&S.block, 1); int f0 = atomic_load(&S.frames); present(&w, 16, 16, 0);
	dispatch_semaphore_wait(S.entered, DISPATCH_TIME_FOREVER);
	int cl0 = mc_closed(); mc_close(w.ch); atomic_store(&S.retry_left, 5);
	usleep(20000);
	CHECK("seam: close waits for the draw that runs: nothing is closed or freed yet", atomic_load(&S.closes) == 0 && mc_closed() == cl0);
	dispatch_semaphore_signal(S.gate);
	int rc = mc_wait_closed(w.ch, 30000); w.ch = NULL;
	CHECK("seam: dh_chan_closed comes after the draw returned; the seam is closed once, after it", rc == 0 && atomic_load(&S.returned) && atomic_load(&S.closes) == 1 && atomic_load(&S.bad) == 0);
	usleep(100000); if (atomic_load(&S.frames) != f0 + 1) printf("  frames %d, before %d\n", atomic_load(&S.frames), f0);
	CHECK("seam: no draw starts after close, a retry does not re-arm", atomic_load(&S.frames) == f0 + 1);
	CHECK("seam: close() runs on the window's own queue", atomic_load(&S.off_queue) == 0);
	gclose(&w, 1);
	S.open_fail = DH_E_PROVIDER; G x; int32_t st = gopen(&x, 1, FOFF, 0, wb(64, 48, 64, 48)); gclose(&x, 1);
	CHECK("seam: a failing open gives its status and leaves nothing", st == DH_E_PROVIDER && mc_reserved() == 0 && stat_of("win_open") == 0 && atomic_load(&S.closes) == 1);
	dhw_set_seam(NULL); (void)p0;
}

// The shortest time between two draws is max(4 ms, the last draw's duration), read on a clock the test moves by hand: while the clock stands
// still no second draw starts (what presents meanwhile joins into one), and when it has moved far enough the last frame is drawn.
static uint64_t fake_now(void) { return atomic_load(&S.fake_ns); }
static void test_gap(void) {
	seam_reset(); dhw_set_seam(&seam); atomic_store(&S.fake_ns, 1000000000ull); __atomic_store_n(&dh_window_now, fake_now, __ATOMIC_RELEASE);
	G w; gopen(&w, 1, FOFF, 0, wb(64, 48, 64, 48)); int n = 1;
	present(&w, 32, 16, 0); wait_until(frames_ge, &n, 30000);
	present(&w, 16, 16, 0); present(&w, 16, 8, 0); usleep(50000);
	CHECK("gap: a present 0 ms after a draw is not drawn yet, two of them are one", atomic_load(&S.frames) == 1);
	atomic_fetch_add(&S.fake_ns, 3ull * 1000000); usleep(50000);
	CHECK("gap: 3 ms after the start of a draw it is still not drawn", atomic_load(&S.frames) == 1);
	atomic_fetch_add(&S.fake_ns, 1ull * 1000000); n = 2; int got = wait_until(frames_ge, &n, 30000); usleep(50000);
	CHECK("gap: at 4 ms the last frame is drawn, once, with the last size", got && atomic_load(&S.frames) == 2 && S.last.w == 16 && S.last.h == 8);
	atomic_store(&S.draw_cost, 20ull * 1000000); present(&w, 8, 8, 0); atomic_fetch_add(&S.fake_ns, 4ull * 1000000); n = 3; wait_until(frames_ge, &n, 30000);
	atomic_store(&S.draw_cost, 0); present(&w, 8, 4, 0); atomic_fetch_add(&S.fake_ns, 5ull * 1000000); usleep(50000);
	CHECK("gap: after a draw that took 20 ms the next one waits 20 ms, not 4", atomic_load(&S.frames) == 3);
	atomic_fetch_add(&S.fake_ns, 15ull * 1000000); n = 4; got = wait_until(frames_ge, &n, 30000);
	CHECK("gap: and it is drawn when they have passed", got && S.last.h == 4);
	__atomic_store_n(&dh_window_now, (uint64_t (*)(void))NULL, __ATOMIC_RELEASE); gclose(&w, 1); dhw_set_seam(NULL);
}

static void test_close_with_retry(void) {
	int c0 = mc_closed(); G w; gopen(&w, 1, FOFF, 0, wb(64, 64, 64, 64));
	int b0 = stat_of("win_busy");
	w.reg->lock_g = 1; w.reg->w = 16; w.reg->h = 16; w.reg->scale_pct = 100; w.reg->present_count = 1; w.reg->notify = 1; dh_bell_ring(w.pbell);
	uint64_t t0 = now_ms(); while (stat_of("win_busy") == b0 && now_ms() < t0 + 30000) usleep(500);
	int armed = stat_of("win_busy") > b0;
	mc_close(w.ch);
	int rc = mc_wait_closed(w.ch, 30000); w.ch = NULL;
	CHECK("close: with a retry pending and the lock held, the window closes and the timer drops its reference", armed && rc == 0 && mc_closed() == c0 + 1 && mc_violations() == 0);
	w.reg->lock_g = 0; gclose(&w, 1);
}

static void test_close_in_flush(void) {
	int c0 = mc_closed(), ok = 1;
	for (int i = 0; i < 300; i++) {
		G w; gopen(&w, 1, FOFF, 0, wb(64, 64, 64, 64));
		for (int k = 0; k < 40 + i % 7; k++) inject(&w, ev(DH_EV_KEY_DOWN, k, 0, 0));
		if (i % 3 == 0) present(&w, 16, 16, 1);
		if (gclose(&w, 1) != 0) ok = 0;
	}
	CHECK("close: with events being flushed and frames taken, 300 times, each closes once", ok && mc_closed() == c0 + 300 && mc_violations() == 0 && mc_reserved() == 0);
}

static struct { G *g; atomic_int got, bad, stall; } C;
static void *consumer(void *a) {
	(void)a; dh_event e;
	for (int i = 0; i < 20000; i++) {
		if (read_events(C.g, &e, 1, 20000) != 1) { atomic_store(&C.stall, 1); return NULL; }
		if (e.type != DH_EV_KEY_DOWN || e.x != i) atomic_fetch_add(&C.bad, 1);
		atomic_store(&C.got, i + 1);
		if (i % 4 == 0) sched_yield();
	}
	return NULL;
}
static void test_stream(void) {
	G w; gopen(&w, 1, FOFF, 0, wb(64, 64, 64, 64)); C.g = &w; pthread_t t; pthread_create(&t, NULL, consumer, NULL);
	for (int i = 0; i < 20000 && !atomic_load(&C.stall); i++) {
		while (i - atomic_load(&C.got) > 3000 && !atomic_load(&C.stall)) usleep(200); // the queue holds 4,096; this keeps it clear of the limit
		if (inject(&w, ev(DH_EV_KEY_DOWN, i, 0, 0)) != DH_OK) break;
	}
	pthread_join(t, NULL);
	CHECK("stream: 20,000 events through a ring that is nearly always full arrive, in order, none late", atomic_load(&C.got) == 20000 && !atomic_load(&C.bad) && !atomic_load(&C.stall));
	CHECK("stream: no connection was ended", mc_disconnects() == 0);
	gclose(&w, 1);
}

static void test_cycles(void) {
	snap_ports(); uint32_t p0 = nports(); portcount ro0 = ports_ro(); int c0 = mc_closed(), ok = 1, gone = 1;
	for (int i = 0; i < 1000; i++) {
		G g; int queue = i % 4 == 3;
		if (gopen(&g, 20 + i % 5, FTEST, 0, queue ? qb() : wb(32, 32, 64, 64)) != DH_OK) { ok = 0; continue; }
		inject(&g, queue ? ev(DH_EV_APP_ACTIVATE, 0, 0, 1) : ev(DH_EV_MOUSE_MOVE, i, i, 0));
		if (!queue && i % 2) present(&g, 32, 32, 1);
		mach_port_t entry = g.entry, bell = g.pbell, rx = g.rx, gb = g.gbell; mach_port_type_t ty;
		if (gclose(&g, 0) != 0) ok = 0;
		gone &= mach_port_type(T, entry, &ty) != KERN_SUCCESS && mach_port_type(T, bell, &ty) != KERN_SUCCESS && mach_port_type(T, gb, &ty) != KERN_SUCCESS;
		mach_port_mod_refs(T, rx, MACH_PORT_RIGHT_RECEIVE, -1);
	}
	CHECK("cycles: 1,000 open and close, each closed once", ok && mc_closed() == c0 + 1000);
	CHECK("cycles: windows, closing windows and charged bytes are back at 0", stat_of("win_open") == 0 && stat_of("win_closing") == 0 && mc_reserved() == 0);
	CHECK("cycles: every cycle released its region, doorbell and the guest's right", gone);
	if (nports() != p0) { fprintf(stderr, "  names %u->%u\n", p0, nports()); dump_new(); }
	CHECK("cycles: the port names are back exactly, the per-thread names of a dispatch worker (reply port, thread, semaphore) grew by at most one each per thread", nports() == p0 && ro_ok(ro0));
	CHECK("no rule of dh_channel.h was broken", mc_violations() == 0);
}

int main(void) {
	{ G g; gopen(&g, 1, FOFF, 0, wb(8, 8, 8, 8)); inject(&g, ev(DH_EV_KEY_DOWN, 0, 0, 0)); gclose(&g, 1); } // the first window makes libdispatch's own ports
	test_stream(); test_seam(); test_gap(); test_close_with_retry(); test_close_in_flush(); test_cycles();
	fails += win_proc_finish(); // the helper process of gopen must have ended with exit 0
	return fails ? 1 : 0;
}
