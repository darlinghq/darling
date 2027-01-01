// SPDX-License-Identifier: GPL-3.0-only
// dh_draw: the draw engine of one window (phase 2). Copies the shared region's pixels into one of two IOSurfaces and hands it over.
// No AppKit, no Mach, no timers: the caller gives the hand-over function and the clock, and gets the retry it has to arrange.
// Threads: dhd_draw runs on the window's draw queue only; dhd_contents_set on the main thread; the two share only a private lock.
#ifndef DH_DRAW_H
#define DH_DRAW_H
#include <stdint.h>
#include <IOSurface/IOSurfaceRef.h>
#include "dh_window_shm.h"

// Bytes of private display surfaces that one owner (a connection, or the provider) may hold. Counted at the current window size.
typedef struct dhd_limit { uint64_t cap, used; } dhd_limit;

enum { DHD_DREW = 0, DHD_IDLE, DHD_BUSY, DHD_LATER, DHD_BAD, DHD_LIMIT, DHD_ERR };
// DHD_DREW: a surface was handed over. IDLE: nothing pending. BUSY: the region lock was not free, try again (the caller backs off from 1 ms).
// LATER: no surface is free, or the size changed twice: retry after retry_ms (8), the damage stays pending. BAD: the frame was invalid and is skipped.
// LIMIT: the surfaces do not fit in the memory limit, the window is not redrawn (the caller logs one line). ERR: IOSurface failed.
typedef struct dhd_result { int status; uint32_t retry_ms, w, h, scale_pct, crc; } dhd_result;

enum { DHD_T_TOUCH = 1, DHD_T_LOCKED = 2, DHD_T_READ = 3 }; // trace points for tests: new surfaces' pages written; region lock taken; size and scale read
typedef struct dhd_host {
	void *ctx;
	// Takes over one retain of s; called on the draw queue with no lock held. Main sets s as the layer contents, then calls dhd_contents_set.
	void (*handover)(void *ctx, IOSurfaceRef s, uint32_t w, uint32_t h, uint32_t scale_pct);
	uint64_t (*now_ns)(void *ctx); // for the 2 ms spin; NULL: no spin
	void (*trace)(void *ctx, int ev); // may be NULL
} dhd_host;
typedef struct dhd_cfg {
	dhw_region *r; uint32_t max_w, max_h, order, alpha;
	dhd_limit *lim_conn, *lim_prov; // either may be NULL
	dhd_host host; int want_crc;
} dhd_cfg;

typedef struct dhd dhd;
dhd *dhd_new(const dhd_cfg *c); // NULL for bad dimensions, order or alpha, or out of memory
void dhd_free(dhd *d);          // gives the counted bytes back
// f: what dhw_take returned with DHW_TAKEN (NULL: retry the damage still pending). Only this call reads pixels, under the region lock.
int dhd_draw(dhd *d, const dhw_frame *f, dhd_result *out);
void dhd_contents_set(dhd *d, IOSurfaceRef s); // main thread: s is now on the layer
uint32_t dhd_surface_crc(IOSurfaceRef s, uint32_t w, uint32_t h); // CRC-32 (zlib) of the w x h pixels, row padding left out
#endif
