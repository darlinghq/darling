// SPDX-License-Identifier: GPL-3.0-only
// dh_window_draw: the dhw_seam that draws a window's frames with dh_draw. Offscreen there is no window to show them: a surface handed over
// counts as on screen at once. Phase 2 replaces the hand-over with the main thread's. Pass &dh_window_draw_seam to dhw_set_seam.
#ifndef DH_WINDOW_DRAW_H
#define DH_WINDOW_DRAW_H
#include "dh_window.h"

extern const dhw_seam dh_window_draw_seam;
extern const dhw_seam dh_window_screen_seam; // the same, with a real window for each one that is not offscreen
// Tests only: a hook that sees the dh_draw trace points (DHD_T_*) on the window's event queue, and a switch for the CRC of each drawn surface.
extern void (*dh_window_draw_hook)(int trace_point);
extern int dh_window_draw_crc;
#ifdef DHW_TEST_HOOKS // only in a test build (window.sh adds the define): the product build has neither
#include <IOSurface/IOSurfaceRef.h>
extern int (*dh_window_draw_fail)(void *ctx);      // handed to dhd_test_fail of each new window: while it returns nonzero, IOSurface creation fails
extern void (*dh_window_draw_handed)(IOSurfaceRef s); // sees each surface at its hand-over (a test makes it look in use)
#endif
typedef struct dh_window_draw_last { uint32_t count, w, h, crc, busy, limit, idle_first, busy_ms_max; } dh_window_draw_last;
// limit: how many draws answered LIMIT; idle_first: the idle calls that followed a hand-over (one each); busy_ms_max: the longest BUSY retry.
void dh_window_draw_set_caps(uint64_t prov, uint64_t conn); // the limits of surface bytes, of the provider and of each connection (512 MiB): a policy; before the first window opens
dh_window_draw_last dh_window_draw_get(void); // the newest drawn surface of any window, how many were drawn in all, and how many tries found the lock held
#endif
