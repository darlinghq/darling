// SPDX-License-Identifier: GPL-3.0-only
// dh_draw: the draw engine of one window (phase 2). Copies the shared region's pixels into one of two IOSurfaces and hands it over.
// No AppKit, no Mach, no timers: the caller gives the hand-over function and the clock, and gets the retry it has to arrange.
// Threads: dhd_draw runs on the window's draw queue only; dhd_contents_set on the main thread; the two share only a private lock.
#ifndef DH_DRAW_H
#define DH_DRAW_H
#include <stdint.h>
#include <IOSurface/IOSurfaceRef.h>
#include "dh_window_shm.h"

// Bytes of private display surfaces that one owner (a connection, or the provider) may hold. A surface is counted from before it is created until
// nobody uses it: after a resize the old ones stay counted while main, the layer or IOSurface may still use them (at most 4 live per window).
typedef struct dhd_limit { uint64_t cap, used; } dhd_limit;

enum { DHD_DREW = 0, DHD_IDLE, DHD_BUSY, DHD_LATER, DHD_BAD, DHD_LIMIT, DHD_ERR };
// What the caller (the window's draw queue) does for each status:
//   DREW   nothing; the surface was handed over. Clear any backoff.
//   IDLE   nothing pending. The engine also let go of retired surfaces that IOSurface no longer uses, with no region lock. Call dhd_draw(d, NULL)
//          once after each dhd_contents_set, on the draw queue (dispatch it there from main; never call dhd_draw on main). If retry_ms is not 0, retired surfaces are still in use: call again after retry_ms, at most 6 times,
//          the engine always gives 16, so the caller doubles it itself each time (16 to 512 ms). After that the next present lets them go, so an idle window may keep their bytes until then.
//   BUSY   the region lock was not free. The engine always gives retry_ms 1: the caller doubles it itself, to 64 ms, on each further BUSY; a doorbell also tries at once.
//   LATER  retry dhd_draw(d, NULL) after retry_ms. Causes: no surface of the current size is free (main has not taken the last hand-over), the size
//          changed twice, a guest that keeps resizing must wait (8, 16, then 32 ms between new sizes), or a new size finds no memory while this
//          window still holds surfaces of another size. the engine grows retry_ms itself, 8, 16, 32, 64, while LATER repeats, and the caller uses it as it is; a retry creates nothing, it costs a few
//          atomic operations. LATER ends when main calls dhd_contents_set for a hand-over, or when memory is free again: it also comes with
//          nothing queued for main, when a small window grows while other windows hold the memory. Polling every 64 ms recovers from that.
//   BAD    the frame was invalid and is skipped; wait for the next present.
//   LIMIT  the window holds nothing that main could let go and its size does not fit in the memory limit, or it holds one surface and no second
//          fits, or only other windows can free memory. Not redrawn; log one line (once per window). Retry with dhd_draw(d, NULL) on the next
//          present and whenever the counted bytes of the shared limit went down, by a close or by another window's draw (another window that
//          shrinks, or lets an old surface go, frees memory without closing). The caller owns dhd_limit: compare its used field before and
//          after each dhd_draw and after each dhd_free, with an atomic load (the engine changes it with atomic operations), and retry the
//          windows that got LIMIT when it went down. The bytes of a retired surface come back when the window answers IDLE or draws after
//          IOSurface stopped using it (see IDLE), so after dhd_contents_set the caller calls dhd_draw(d, NULL) as described there. Without that an idle
//          window keeps its old bytes, and another window at LIMIT stays there until it draws or closes. A window that fits alone, or whose memory is freed, draws again at
//          once: resizing makes one surface first (when an older one is still on screen and keeps its bytes), main sets it, the older is let go
//          and the second is made. That is at most 3 retries after main has run.
//   ERR    IOSurface failed; log once per window, wait for the next present. Also when the second surface of a window failed to be made 3 times in a
//          row and nothing can be drawn (never when a surface is free). Then retry_ms is 1000 while the frame is still pending: call
//          dhd_draw(d, NULL) after retry_ms, as it is: the engine doubles the time itself (1000, 2000, 4000, 8000, 16000, 32000) and the caller must not double it again (at most 6 tries); such a retry creates once. A present gives the whole set of six tries again. Stop the
//          retry timer before dhd_free and before the window is resized by the caller's own code; a retry after a size change works for the new size.
//          When retry_ms is 0 only a present tries again. The count restarts on a success or a size change.
// Lock time: the first whole-frame draw of a size was measured (4096x4096, in-process) no slower than later ones once load noise is taken out.
// A first read of the guest's mapping in the provider's process may still fault under the lock; that cannot be measured in-process (W10).
typedef struct dhd_result { int status; uint32_t retry_ms, w, h, scale_pct, crc; } dhd_result;

enum { DHD_T_TOUCH = 1, DHD_T_LOCKED = 2, DHD_T_READ = 3, DHD_T_CREATE = 4, DHD_T_RELEASE = 5 }; // trace points for tests: a new pair made and its pages written; region lock taken; size and scale read; just before an IOSurface is created (its bytes are counted by then); just before a surface is released (no private lock is held)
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
void dhd_free(dhd *d);          // gives the counted bytes back. Call it only after the last queued hand-over block has run: main may still hold a surface, and it is uncounted
// f: what dhw_take returned with DHW_TAKEN (NULL: retry the damage still pending). Only this call reads pixels, under the region lock.
int dhd_draw(dhd *d, const dhw_frame *f, dhd_result *out);
void dhd_contents_set(dhd *d, IOSurfaceRef s); // main thread: s is now on the layer. Not after dhd_free, which frees d (a use after free).
uint32_t dhd_live(dhd *d);             // surfaces this window holds now (at most 4: the current pair and the previous pair while main may use it)
void dhd_test_fail(dhd *d, int (*fail)(void *ctx)); // tests only: while fail returns nonzero, IOSurface creation fails
int dhd_mu_held(dhd *d);               // tests only: the private lock is held by someone
IOSurfaceRef dhd_peek(dhd *d, uint32_t i); // tests only: slot i (0..3) or NULL, no retain, draw queue only
uint32_t dhd_surface_crc(IOSurfaceRef s, uint32_t w, uint32_t h); // CRC-32 (zlib) of the w x h pixels, row padding left out
#endif
