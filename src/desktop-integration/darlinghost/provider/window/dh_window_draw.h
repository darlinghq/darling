// SPDX-License-Identifier: GPL-3.0-only
// dh_window_draw: the dhw_seam that draws a window's frames with dh_draw. Offscreen there is no window to show them: a surface handed over
// counts as on screen at once. Phase 2 replaces the hand-over with the main thread's. Pass &dh_window_draw_seam to dhw_set_seam.
#ifndef DH_WINDOW_DRAW_H
#define DH_WINDOW_DRAW_H
#include "dh_window.h"

extern const dhw_seam dh_window_draw_seam;
// Tests only: a hook that sees the dh_draw trace points (DHD_T_*) on the window's event queue, and a switch for the CRC of each drawn surface.
extern void (*dh_window_draw_hook)(int trace_point);
extern int dh_window_draw_crc;
typedef struct dh_window_draw_last { uint32_t count, w, h, crc, busy; } dh_window_draw_last;
dh_window_draw_last dh_window_draw_get(void); // the newest drawn surface of any window, how many were drawn in all, and how many tries found the lock held
#endif
