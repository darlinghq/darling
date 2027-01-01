// SPDX-License-Identifier: GPL-3.0-only
// dh_window: the window kind of the provider (ids 1200-1399), phase 1 (offscreen). Provider-internal.
// The drawing sits behind a seam: dhw_seam is what dh_draw needs from a window, and the default does nothing. Phase 2 sets its own
// before the first connection.
#ifndef DH_WINDOW_H
#define DH_WINDOW_H
#include "dh_channel.h"
#include "dh_window_shm.h"
#include "dh_window_proto.h"

extern const dh_channel_ops dh_window_ops;

// The reasons the window kind gives to dh_chan_disconnect (the core logs the number; the kind logs the words too).
enum { DHW_DISC_PRESENT_DONE_OVERFLOW = 1, DHW_DISC_BAD_RING_TAIL, DHW_DISC_QUEUE_OVERFLOW, DHW_DISC_TOO_MANY_REQUESTS };

// conn: the connection's id (the seam counts surface bytes for each connection). win and wake: wake(win) asks the window to draw again (dhw_seam.frame with f NULL) on its own queue. It may be called from any thread, takes no lock
// that a caller could hold while it waits, never blocks, and does nothing once the window is closing. The seam may call it until its close() returns;
// close() is called before the window object is freed, so win is valid for all of that time.
typedef struct dhw_seam_cfg { dhw_region *r; uint32_t max_w, max_h, order, alpha, conn; void *win; void (*wake)(void *win);
	int offscreen; uint32_t w, h, scale_pct, style; // as the program asked for them
	void (*event)(void *win, const dh_event *ev); // an event for the program; any thread, under the same rules as wake
} dhw_seam_cfg;
enum { DHW_DRAW_DONE = 0, DHW_DRAW_RETRY = 1 };
// Called on the window's event queue, one call at a time per window, and never after close: the last release of the window calls close(), on the window's own queue.
// open: a status other than DH_OK fails the window's open with it. frame: f is a frame dhw_take accepted (NULL: the retry of the damage
// still pending). DHW_DRAW_RETRY: call again after *retry_ms (0: 8 ms).
typedef struct dhw_seam {
	int32_t (*open)(const dhw_seam_cfg *c, void **ctx);
	int (*frame)(void *ctx, const dhw_frame *f, uint32_t *retry_ms);
	void (*close)(void *ctx);
	// Only for windows on the screen; both NULL: the provider cannot show a window. set: an accepted SET, on the control queue, must not wait.
	// screens: fills *out if the screen exists, returns how many there are; on the control queue.
	void (*set)(void *ctx, const dhw_set_body *b);
	uint32_t (*screens)(uint32_t index, dh_screen_info_t *out);
	// The menu bar (dh_window_menu.h); set together with the two above. who is a connection's queue, event as in dhw_seam_cfg.
	int32_t (*menu)(void *who, void (*event)(void *, const dh_event *), const void *body, uint32_t size, uint32_t *serial);
	int32_t (*quit_answer)(void *who, uint32_t asking);
	void (*menu_gone)(void *who);
	void (*menu_full)(void *who);
} dhw_seam;
// Before the first open; NULL restores the default. Windows already open keep the seam they were opened with.
void dhw_set_seam(const dhw_seam *s);
#ifdef DHW_TEST_HOOKS
extern uint64_t (*dh_window_now)(void); // test build only: the clock of the draw gap and the event times (NULL: the real one)
#endif
#endif
