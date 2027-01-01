// SPDX-License-Identifier: GPL-3.0-only
// win_hostile: a guest that holds the writable entry of a window's region and changes the cache mode of its memory (modes 2 and 4: an
// unaligned access then ends the process in SIGBUS, an atomic read-modify-write in SIGBUS or SIGILL), ignores the region lock and scribbles
// over the pixels while the provider draws. The guest is a second process (win_proc.h); the provider is this one, with the real draw engine.
// A signal in this process is a FAIL, and the provider must still serve another client afterwards. Output rules as in win_test.c.
#include "win_helpers.h"
#include "dh_draw.h"
#include "dh_window_draw.h"

static uint32_t pix[64 * 64];
static void fill(uint32_t w, uint32_t h, uint32_t seed) { for (uint32_t i = 0; i < w * h; i++) pix[i] = 0xFF000000u | (seed * 2654435761u + i * 40503u); }
static int32_t put(G *g, uint32_t w, uint32_t h) {
	dh_present_desc d = { w, h, w, 100, 0 }; dhw_wait wt = { 1000000, NULL, NULL };
	int32_t st = dhw_publish(g->reg, g->max_w, g->max_h, &d, pix, sizeof pix, NULL, 0, 0, &wt);
	dh_bell_ring(g->pbell); return st;
}
static int drawn_ge(void *a) { return dh_window_draw_get().count >= *(uint32_t *)a; }

static const char *where = "start";
static void on_signal(int sig) { // the provider itself was ended: that is the fault this test is about
	char b[160]; int n = snprintf(b, sizeof b, "FAIL hostile: the provider was ended by signal %d (%s)\n", sig, where);
	(void)!write(1, b, (size_t)n); _exit(1);
}
static dispatch_semaphore_t entered, gate; static atomic_int hook_mode;
static void hook(int ev) { // the draw holds the region lock and waits: the guest changes the mode meanwhile
	if (ev == DHD_T_LOCKED && atomic_load(&hook_mode) == 1 && atomic_exchange(&hook_mode, 0)) { dispatch_semaphore_signal(entered); dispatch_semaphore_wait(gate, DISPATCH_TIME_FOREVER); }
}

// One run: a window of our own, the guest process attacks it. when 0: the mode changes before the first frame; when 1: while a draw runs.
static void run(uint32_t mode, int via, int when) {
	char nm[160]; G w;
	snprintf(nm, sizeof nm, "hostile: mode %u %s, %s: the guest's attack happened", mode, via ? "through its own mapping" : "on the entry", when ? "while a draw runs" : "before the first frame");
	if (gopen(&w, 1, FOFF, 0, wb(64, 48, 64, 48)) != DH_OK) { CHECK(nm, 0); return; }
	uint32_t n = dh_window_draw_get().count + 1, rc = 0;
	if (!when) {
		where = "cache change before the first frame";
		rc = win_proc_cache(w.entry, w.pbell, w.region_bytes, mode, via);
		CHECK(nm, rc == 0);
		where = "first frame"; win_proc_frame(32, 16, 0, 2); wait_until(drawn_ge, &n, 30000);
		n = dh_window_draw_get().count + 1; where = "damage draw at an odd column";
		win_proc_frame(32, 16, 1, 2); wait_until(drawn_ge, &n, 30000);
	} else {
		win_proc_cache(w.entry, w.pbell, w.region_bytes, 0, 0); // mode 0 is the default mode: the guest only maps the region, nothing is attacked yet
		where = "first frame, honest"; fill(32, 16, 1); put(&w, 32, 16); wait_until(drawn_ge, &n, 30000);
		uint32_t b0 = dh_window_draw_get().count; n = b0 + 1;
		where = "cache change while the draw holds the lock"; atomic_store(&hook_mode, 1);
		win_proc_frame(32, 16, 1, 1); // the draw starts, holds the lock and waits in the hook
		dispatch_semaphore_wait(entered, DISPATCH_TIME_FOREVER);
		rc = win_proc_cache(w.entry, w.pbell, w.region_bytes, mode, via);
		win_proc_scribble(4); // and the guest ignores the lock and writes over the pixels
		CHECK(nm, rc == 0);
		where = "draw after the change"; dispatch_semaphore_signal(gate); wait_until(drawn_ge, &n, 30000);
		n = dh_window_draw_get().count + 1; where = "damage draw at an odd column"; win_proc_frame(32, 16, 1, 3); wait_until(drawn_ge, &n, 30000);
	}
	// The event ring as the target: after the change the provider writes 600 events into guest-writable memory, past the end of the ring
	// twice; the guest reads them in between.
	where = "event ring"; int ring_ok = 1; uint32_t base = __atomic_load_n(&w.reg->head, __ATOMIC_RELAXED);
	for (int rd = 0; rd < 3 && ring_ok; rd++) {
		for (uint32_t i = 0; i < 200; i++) inject(&w, ev(DH_EV_KEY_DOWN, i + 1, 0, 0));
		uint32_t want = base + (uint32_t)(rd + 1) * 200;
		for (uint64_t end = now_ms() + 30000; __atomic_load_n(&w.reg->head, __ATOMIC_RELAXED) < want && now_ms() < end; ) usleep(500);
		ring_ok = __atomic_load_n(&w.reg->head, __ATOMIC_RELAXED) >= want; // a late present-done may add one
		win_proc_drain();
	}
	snprintf(nm, sizeof nm, "hostile: mode %u %s, %s: 600 events went through the event ring", mode, via ? "through its own mapping" : "on the entry", when ? "while a draw runs" : "before the first frame");
	CHECK(nm, ring_ok);
	snprintf(nm, sizeof nm, "hostile: mode %u %s, %s: the provider drew and is alive", mode, via ? "through its own mapping" : "on the entry", when ? "while a draw runs" : "before the first frame");
	CHECK(nm, dh_window_draw_get().count >= n);
	where = "close"; int cl = gclose(&w, 1);
	CHECK("hostile: the window closes once", cl == 0 && mc_violations() == 0);
	// Another client, afterwards: its window opens, is drawn and closes.
	where = "another client"; G o; n = dh_window_draw_get().count + 1;
	int ok = gopen(&o, 2, FOFF, 0, wb(64, 48, 64, 48)) == DH_OK;
	if (ok) { fill(16, 16, 9); put(&o, 16, 16); ok = wait_until(drawn_ge, &n, 30000); gclose(&o, 1); }
	CHECK("hostile: another client is still served", ok);
	where = "next run";
}

int main(void) {
	entered = dispatch_semaphore_create(0); gate = dispatch_semaphore_create(0);
	signal(SIGBUS, on_signal); signal(SIGILL, on_signal); signal(SIGSEGV, on_signal);
	dhw_set_seam(&dh_window_draw_seam); dh_window_draw_hook = hook; dh_window_draw_crc = 0;
	for (int when = 0; when < 2; when++) for (int via = 0; via < 2; via++) { run(DH_HOSTILE_SIGBUS, via, when); run(DH_HOSTILE_SIGILL, via, when); }
	fails += win_proc_finish();
	printf("win_hostile: %s\n", fails ? "FAILED" : "ok"); return fails ? 1 : 0;
}
