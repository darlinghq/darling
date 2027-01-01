// SPDX-License-Identifier: GPL-3.0-only
// first_window: a native arm64 guest with libdarlinghost and libSystem only: one window of one colour on the screen. Prints each event;
// a click changes the colour, the close button ends the program. Built and run by hand with the launch lane's start script.
#include "darlinghost.h"
#include <stdint.h>
extern int dprintf(int, const char *, ...);
extern void _exit(int) __attribute__((noreturn));
enum { W = 480, H = 320 };
static uint32_t px[W * H];
static int32_t paint(uint32_t c, uint32_t win, uint32_t bgra) {
	for (int i = 0; i < W * H; i++) px[i] = bgra;
	dh_present_desc p = { W, H, W, 100, 0 };
	return dh_present(c, win, &p, px, sizeof px, 0, 0);
}
int main(void) {
	uint32_t c = 0, v = 0, mode = 0, win = 0, clicks = 0; int32_t r; dh_event e;
	if ((r = dh_connect(DH_API_VERSION, 0, &c, &v, &mode))) { dprintf(1, "connect %d\n", r); _exit(1); }
	dh_window_desc d = { 0, 0, W, H, W, H, DH_STYLE_TITLED | DH_STYLE_CLOSABLE, 100, DH_PIX_BGRA_LE, DH_ALPHA_PREMUL };
	if ((r = dh_window_create(c, &d, &win))) { dprintf(1, "create %d\n", r); _exit(2); }
	static const char title[] = "Darling: first window";
	r = dh_window_set(c, win, DH_WSET_TITLE, 0, title, sizeof title - 1);
	dprintf(1, "window %u title %d present %d show %d\n", win, r, paint(c, win, 0xff0080ffu), dh_window_set(c, win, DH_WSET_SHOW, 0, 0, 0));
	for (;;) {
		if ((r = dh_next_event(c, win, &e, DH_WAIT_FOREVER))) { dprintf(1, "next_event %d\n", r); break; }
		if (e.type == DH_EV_MOUSE_DOWN) { dprintf(1, "click %u at %d,%d button %u inside %u\n", ++clicks, e.x, e.y, e.code, e.flags & DH_EVF_INSIDE); paint(c, win, clicks & 1 ? 0xff20c040u : 0xff0080ffu); }
		else if (e.type == DH_EV_CLOSE_REQUEST) { dprintf(1, "close\n"); break; }
		else if (e.type != DH_EV_MOUSE_MOVE) dprintf(1, "event %u code %u x %d y %d\n", e.type, e.code, e.x, e.y);
	}
	r = dh_window_destroy(c, win);
	dprintf(1, "destroy %d disconnect %d\n", r, dh_disconnect(c));
	_exit(0);
}
