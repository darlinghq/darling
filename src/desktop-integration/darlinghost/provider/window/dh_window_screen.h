// SPDX-License-Identifier: GPL-3.0-only
// dh_window_screen: the real window of a dh_window, AppKit. Used only when the provider does not run offscreen.
// Threads: the calls below may come from any thread; what touches AppKit is queued to the main thread and nothing here waits for it.
#ifndef DH_WINDOW_SCREEN_H
#define DH_WINDOW_SCREEN_H
#include "dh_draw.h"
#include "dh_window.h"

typedef struct dhs_win dhs_win;
int dhs_available(void);               // this login session has a window server
void dhs_main(int activate) __attribute__((noreturn)); // runs AppKit's loop on the main thread, which also serves the main queue; in place of dispatch_main().
                                       // activate 0: a shown window comes to the front but never takes the keyboard by itself (test runs on a Mac in use)
dhs_win *dhs_open(const dhw_seam_cfg *c, dhd *d); // the window is made hidden, in the middle of the screen; NULL: out of memory
void dhs_surface(dhs_win *w, IOSurfaceRef s);     // takes over one retain of s; main puts it on the layer, then tells the engine and wakes the window
void dhs_set(dhs_win *w, const dhw_set_body *b);
void dhs_close(dhs_win *w); // after it returns no event, no wake and no call to the engine comes any more; the NSWindow goes later, on main
uint32_t dhs_screens(uint32_t index, dh_screen_info_t *out); // main thread: fills *out if index exists, returns how many there are
#endif
