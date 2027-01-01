// SPDX-License-Identifier: GPL-3.0-only
// dh_window_draw: see dh_window_draw.h. Maps the results of dhd_draw to the seam's: the retries are the window's, this only says when.
#include "dh_window_draw.h"
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <os/lock.h>
#include "dh_draw.h"
#include "dh_log.h"
#include "dh_window_menu.h"
#include "dh_window_screen.h"
#include "dh_channel.h"

void (*dh_window_draw_hook)(int trace_point);
int dh_window_draw_crc;
#ifdef DHW_TEST_HOOKS
int (*dh_window_draw_fail)(void *ctx);
void (*dh_window_draw_handed)(IOSurfaceRef s);
#endif
static atomic_uint n_drawn, n_busy, last_w, last_h, last_crc, n_limit, n_idle_first, n_idle_retry, busy_ms_max;
dh_window_draw_last dh_window_draw_get(void) {
	return (dh_window_draw_last){ atomic_load(&n_drawn), atomic_load(&last_w), atomic_load(&last_h), atomic_load(&last_crc), atomic_load(&n_busy), atomic_load(&n_limit), atomic_load(&n_idle_first), atomic_load(&busy_ms_max) };
}

// Queues: dhw_seam.open and close run on the control queue (open makes no surface; close frees the engine). frame runs on the window's own
// queue q, one call at a time, and is the only caller of dhd_draw (the offscreen hand-over sets the contents at once, inside dhd_draw, on q).
// Nothing here waits for main or for another window, so nothing on the control queue can wait for a draw.
typedef struct wd {
	dhs_win *scr;                   // the real window; NULL offscreen
	dhd *d; void *win; void (*wake)(void *win);
	uint32_t conn; int conn_slot; dhd_limit *cl; // the connection's byte count (conns[conn_slot].lim)
	uint32_t backoff_ms;            // BUSY: the engine always says 1, this doubles it to 64
	uint32_t idle_tries, idle_ms;   // IDLE with a retry: the engine always says 16, this doubles it to 512, at most 6 tries
	int idle_due;                   // a surface was handed over: one idle call follows (q only)
	int limit_logged, err_logged;
	int in_limit;                   // registered in the list of windows that wait for memory (guarded by lim_mu)
} wd;

// The limits of private display surface bytes: one for the provider and one for each connection (512 MiB, a policy that W6c and the core
// decide; freed with the connection's last window). The engine counts every surface in both.
static dhd_limit prov_lim = { .cap = 1ull << 30 };
static uint64_t conn_cap = 512ull << 20;
void dh_window_draw_set_caps(uint64_t prov, uint64_t conn) { prov_lim.cap = prov; conn_cap = conn; } // before the first window opens
static uint64_t lim_used(void) { return __atomic_load_n(&prov_lim.used, __ATOMIC_RELAXED); }
static uint64_t conn_used(const wd *x) { return __atomic_load_n(&x->cl->used, __ATOMIC_RELAXED); }

static os_unfair_lock lim_mu = OS_UNFAIR_LOCK_INIT;
static struct { uint32_t conn; int refs; dhd_limit lim; } conns[DH_CHAN_MAX_TOTAL]; // guarded by lim_mu for conn and refs
static int conn_get(uint32_t conn, dhd_limit **lim) { // -1: no slot
	int at = -1;
	os_unfair_lock_lock(&lim_mu);
	for (int i = 0; i < DH_CHAN_MAX_TOTAL; i++) {
		if (conns[i].refs && conns[i].conn == conn) { at = i; break; }
		if (!conns[i].refs && at < 0) at = i;
	}
	if (at >= 0) { if (!conns[at].refs) { conns[at].conn = conn; conns[at].lim.cap = conn_cap; } conns[at].refs++; *lim = &conns[at].lim; }
	os_unfair_lock_unlock(&lim_mu);
	return at;
}
static void conn_put(int slot) {
	os_unfair_lock_lock(&lim_mu);
	if (--conns[slot].refs == 0) conns[slot].lim.used = 0; // the last window of the connection: its bytes are all given back by now
	os_unfair_lock_unlock(&lim_mu);
}

// Windows that answered DHD_LIMIT and wait for memory. A window is registered until the used bytes go down (it is then woken, once), until it
// draws with another status, or until it closes. wake() is called with lim_mu held: it only raises the window's count while it is not 0 and
// dispatches a block to the window's own queue, it never blocks and takes no other lock, and the window cannot go away before it is unregistered.
static wd *lim_wait[DH_CHAN_MAX_TOTAL];
static void lim_register(wd *x) {
	os_unfair_lock_lock(&lim_mu);
	if (!x->in_limit) for (int i = 0; i < DH_CHAN_MAX_TOTAL; i++) if (!lim_wait[i]) { lim_wait[i] = x; x->in_limit = 1; break; }
	os_unfair_lock_unlock(&lim_mu);
}
static void lim_unregister(wd *x) {
	os_unfair_lock_lock(&lim_mu);
	if (x->in_limit) for (int i = 0; i < DH_CHAN_MAX_TOTAL; i++) if (lim_wait[i] == x) lim_wait[i] = NULL;
	x->in_limit = 0;
	os_unfair_lock_unlock(&lim_mu);
}
static atomic_uint n_wakes;
// The counted bytes went down: one wake for each window that waits. A drop of the provider's bytes wakes all of them; a drop of only a
// connection's bytes wakes the waiting windows of that connection (conn_only).
static void lim_wake(wd *self, int conn_only, uint32_t conn) {
	os_unfair_lock_lock(&lim_mu);
	for (int i = 0; i < DH_CHAN_MAX_TOTAL; i++) {
		wd *x = lim_wait[i];
		if (!x || x == self || (conn_only && x->conn != conn)) continue;
		lim_wait[i] = NULL; x->in_limit = 0;
		if (x->wake) { x->wake(x->win); atomic_fetch_add(&n_wakes, 1); }
	}
	os_unfair_lock_unlock(&lim_mu);
}
static void lim_after(wd *x, uint64_t before_p, uint64_t before_c) { // compare after a dhd_draw or a dhd_free
	if (lim_used() < before_p) lim_wake(x, 0, 0);
	else if (conn_used(x) < before_c) lim_wake(x, 1, x->conn);
}

// Offscreen the surface is never shown: it is on the layer as soon as it is handed over, so the idle call that must follow every
// dhd_contents_set is due now (it is made by draw_frame, on this queue, after dhd_draw returns: never inside the hand-over).
static void handover(void *ctx, IOSurfaceRef s, uint32_t w, uint32_t h, uint32_t scale_pct) {
	wd *x = ctx; (void)w; (void)h; (void)scale_pct;
#ifdef DH_ONSCREEN
	if (x->scr) { x->idle_tries = 0; x->idle_ms = 0; dhs_surface(x->scr, s); return; } // main sets it and wakes the window for the idle call
#endif
	dhd_contents_set(x->d, s);
#ifdef DHW_TEST_HOOKS
	if (dh_window_draw_handed) dh_window_draw_handed(s);
#endif
	CFRelease(s);
	x->idle_due = 1; x->idle_tries = 0; x->idle_ms = 0;
}
static uint64_t now_ns(void *ctx) { (void)ctx; return clock_gettime_nsec_np(CLOCK_UPTIME_RAW); }
static void trace(void *ctx, int ev) { (void)ctx; if (dh_window_draw_hook) dh_window_draw_hook(ev); }

static int32_t draw_open(const dhw_seam_cfg *c, void **ctx) {
	wd *x = calloc(1, sizeof *x);
	if (!x) return DH_E_PROVIDER;
	x->win = c->win; x->wake = c->wake; x->conn = c->conn;
	x->conn_slot = conn_get(c->conn, &x->cl);
	if (x->conn_slot < 0) { free(x); return DH_E_LIMIT; }
	dhd_cfg dc = { .r = c->r, .max_w = c->max_w, .max_h = c->max_h, .order = c->order, .alpha = c->alpha, .lim_conn = x->cl, .lim_prov = &prov_lim,
	               .host = { .ctx = x, .handover = handover, .now_ns = now_ns, .trace = trace }, .want_crc = dh_window_draw_crc };
	x->d = dhd_new(&dc);
	if (!x->d) { conn_put(x->conn_slot); free(x); return DH_E_PROVIDER; }
#ifdef DHW_TEST_HOOKS
	if (dh_window_draw_fail) dhd_test_fail(x->d, dh_window_draw_fail);
#endif
#ifdef DH_ONSCREEN
	if (!c->offscreen && !(x->scr = dhs_open(c, x->d))) { dhd_free(x->d); conn_put(x->conn_slot); free(x); return DH_E_PROVIDER; }
#endif
	*ctx = x;
	return DH_OK;
}

// One dhd_draw and what follows from its answer. The counted bytes are compared before and after: when they went down (this window let a
// surface go) every window that waits for memory is woken, once.
static int draw_once(wd *x, const dhw_frame *f, uint32_t *retry_ms) {
	dhd_result r; uint64_t before = lim_used(), before_c = conn_used(x);
	dhd_draw(x->d, f, &r);
	lim_after(x, before, before_c);
	if (r.status != DHD_LIMIT) lim_unregister(x);
	switch (r.status) {
	case DHD_BUSY: // the lock is held. The engine says 1; doubled here: 1, 2, 4 ... 64 ms
		atomic_fetch_add(&n_busy, 1);
		x->backoff_ms = x->backoff_ms ? (x->backoff_ms < 64 ? x->backoff_ms * 2 : 64) : 1;
		atomic_store(&busy_ms_max, x->backoff_ms > atomic_load(&busy_ms_max) ? x->backoff_ms : atomic_load(&busy_ms_max));
		*retry_ms = x->backoff_ms;
		return DHW_DRAW_RETRY;
	case DHD_LATER: // taken as the engine gives it: it grows it itself
		x->backoff_ms = 0; *retry_ms = r.retry_ms ? r.retry_ms : 8; return DHW_DRAW_RETRY;
	case DHD_IDLE: // the engine says 16 while retired surfaces are still in use: doubled here, 16 to 512 ms, at most 6 tries
		x->backoff_ms = 0;
		if (r.retry_ms && x->idle_tries < 6) {
			x->idle_ms = x->idle_ms ? (x->idle_ms < 512 ? x->idle_ms * 2 : 512) : 16;
			x->idle_tries++; *retry_ms = x->idle_ms; atomic_fetch_add(&n_idle_retry, 1);
			return DHW_DRAW_RETRY;
		}
		return DHW_DRAW_DONE;
	case DHD_DREW:
		atomic_store(&last_w, r.w); atomic_store(&last_h, r.h); atomic_store(&last_crc, r.crc); atomic_fetch_add(&n_drawn, 1);
		break;
	case DHD_LIMIT:
		atomic_fetch_add(&n_limit, 1);
		if (!x->limit_logged) { x->limit_logged = 1; dh_log_guest("dh-window: the surfaces do not fit in the memory limit; the window is redrawn when memory is free\n"); }
		lim_register(x); // and is retried by the next present, or when the counted bytes go down
		if (lim_used() < before || conn_used(x) < before_c) { lim_unregister(x); *retry_ms = 8; return DHW_DRAW_RETRY; } // they went down while this call ran: the wake would have missed this window
		break;
	case DHD_ERR: // log once; with a retry time the engine doubles it itself (1000 ... 32000, at most 6 tries): taken as it is. Without one only a present tries again
		if (!x->err_logged) { x->err_logged = 1; dh_log_guest("dh-window: IOSurface failed\n"); }
		x->backoff_ms = 0;
		if (r.retry_ms) { *retry_ms = r.retry_ms; return DHW_DRAW_RETRY; }
		return DHW_DRAW_DONE;
	default: break; // a frame that was not valid and is skipped
	}
	x->backoff_ms = 0;
	return DHW_DRAW_DONE;
}

static int draw_frame(void *ctx, const dhw_frame *f, uint32_t *retry_ms) {
	wd *x = ctx;
	if (f) { x->idle_tries = 0; x->idle_ms = 0; } // a present cancels the idle series; the engine restarts its own counts
	int rc = draw_once(x, f, retry_ms);
	for (int k = 0; x->idle_due && k < 4; k++) { // the idle call after each hand-over, once
		x->idle_due = 0; atomic_fetch_add(&n_idle_first, 1);
		uint32_t ms2 = 0; int rc2 = draw_once(x, NULL, &ms2);
		if (rc2 == DHW_DRAW_RETRY) { rc = rc2; *retry_ms = ms2; }
	}
	return rc;
}

// close() runs on the window's own queue after the last frame and after the window's timer is cancelled, which holds a reference until then; only
// for an open that failed does it run on the control queue. So no timer is left at dhd_free. The window leaves the waiting list first, so a
// wake can no longer reach it, and dhd_free gives its bytes back: that is a drop too.
static void draw_close(void *ctx) {
	wd *x = ctx; lim_unregister(x);
#ifdef DH_ONSCREEN
	if (x->scr) dhs_close(x->scr); // first: no wake, event or dhd_contents_set after this
#endif
	uint64_t before = lim_used(), before_c = conn_used(x);
	dhd_free(x->d);
	lim_after(x, before, before_c);
	conn_put(x->conn_slot);
	free(x);
}

const dhw_seam dh_window_draw_seam = { .open = draw_open, .frame = draw_frame, .close = draw_close };
#ifdef DH_ONSCREEN
static void draw_set(void *ctx, const dhw_set_body *b) { dhs_set(((wd *)ctx)->scr, b); }
const dhw_seam dh_window_screen_seam = { draw_open, draw_frame, draw_close, draw_set, dhs_screens, dhs_menu, dhs_menu_answer, dhs_menu_gone, dhs_menu_full };
#endif
