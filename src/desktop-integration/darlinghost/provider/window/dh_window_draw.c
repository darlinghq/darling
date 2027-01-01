// SPDX-License-Identifier: GPL-3.0-only
// dh_window_draw: see dh_window_draw.h. Maps the results of dhd_draw to the seam's: the retries are the window's, this only says when.
#include "dh_window_draw.h"
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "dh_draw.h"

void (*dh_window_draw_hook)(int trace_point);
int dh_window_draw_crc;
static atomic_uint n_drawn, n_busy, last_w, last_h, last_crc;
dh_window_draw_last dh_window_draw_get(void) {
	return (dh_window_draw_last){ atomic_load(&n_drawn), atomic_load(&last_w), atomic_load(&last_h), atomic_load(&last_crc), atomic_load(&n_busy) };
}

typedef struct wd { dhd *d; uint32_t backoff_ms; int limit_logged, err_logged; } wd;

// Offscreen the surface is never shown: it is on the layer as soon as it is handed over.
static void handover(void *ctx, IOSurfaceRef s, uint32_t w, uint32_t h, uint32_t scale_pct) {
	wd *x = ctx; (void)w; (void)h; (void)scale_pct;
	dhd_contents_set(x->d, s);
	CFRelease(s);
}
static uint64_t now_ns(void *ctx) { (void)ctx; return clock_gettime_nsec_np(CLOCK_UPTIME_RAW); }
static void trace(void *ctx, int ev) { (void)ctx; if (dh_window_draw_hook) dh_window_draw_hook(ev); }

static int32_t draw_open(const dhw_seam_cfg *c, void **ctx) {
	wd *x = calloc(1, sizeof *x);
	if (!x) return DH_E_PROVIDER;
	dhd_cfg dc = { .r = c->r, .max_w = c->max_w, .max_h = c->max_h, .order = c->order, .alpha = c->alpha,
	               .host = { .ctx = x, .handover = handover, .now_ns = now_ns, .trace = trace }, .want_crc = dh_window_draw_crc };
	x->d = dhd_new(&dc);
	if (!x->d) { free(x); return DH_E_PROVIDER; }
	*ctx = x;
	return DH_OK;
}

static int draw_frame(void *ctx, const dhw_frame *f, uint32_t *retry_ms) {
	wd *x = ctx; dhd_result r;
	dhd_draw(x->d, f, &r);
	switch (r.status) {
	case DHD_BUSY: // the lock is held: 1, 2, 4 ... 64 ms
		atomic_fetch_add(&n_busy, 1);
		x->backoff_ms = x->backoff_ms ? (x->backoff_ms < 64 ? x->backoff_ms * 2 : 64) : 1;
		*retry_ms = x->backoff_ms;
		return DHW_DRAW_RETRY;
	case DHD_LATER: x->backoff_ms = 0; *retry_ms = r.retry_ms ? r.retry_ms : 8; return DHW_DRAW_RETRY;
	case DHD_DREW:
		atomic_store(&last_w, r.w); atomic_store(&last_h, r.h); atomic_store(&last_crc, r.crc); atomic_fetch_add(&n_drawn, 1);
		break;
	case DHD_LIMIT:
		if (!x->limit_logged) { x->limit_logged = 1; fprintf(stderr, "dh-window: the surfaces do not fit in the memory limit; the window is not redrawn\n"); }
		break;
	case DHD_ERR:
		if (!x->err_logged) { x->err_logged = 1; fprintf(stderr, "dh-window: IOSurface failed\n"); }
		break;
	default: break; // idle, or a frame that was not valid and is skipped
	}
	x->backoff_ms = 0;
	return DHW_DRAW_DONE;
}

static void draw_close(void *ctx) { wd *x = ctx; dhd_free(x->d); free(x); }

const dhw_seam dh_window_draw_seam = { draw_open, draw_frame, draw_close };
