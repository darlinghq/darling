// SPDX-License-Identifier: GPL-3.0-only
// g2b_guest: reactive G2b guest (spec: check_g2b.py). Responds to DMFB_EV_RESIZE, mouse, text and close events.
// Usage: g2b_guest SHM_PATH [oversize|badscale]. A close event ends it with exit 0.
#define DMG_NAME "g2b-guest: "
#include "dmdraw.h"
#include "dmfb_guest.h"

#define BG 0xFF101820u
#define PANEL 0xFF202C38u
#define BORDER 0xFFFFFFFFu
#define SCALE_BAR 0xFFFFB020u

static dm_fb F;
static uint32_t W, Hh, max_w, max_h, scale, nev, ntyped;
static int32_t mx, my;
static char typed[28];

static char *put_u(char *p, uint32_t v) {
	char t[12];
	int n = 0;
	do t[n++] = (char)('0' + v % 10); while ((v /= 10) != 0);
	while (n) *p++ = t[--n];
	return p;
}

static void draw_scene(uint32_t *fb) {
	char buf[32], *p;
	F = (dm_fb){fb, W, W, Hh};
	dm_clear(&F, BG);
	dm_outline(&F, 0, 0, (int32_t)W, (int32_t)Hh, BORDER);
	dm_rect(&F, 4, 4, (int32_t)(scale / 2u), 8, SCALE_BAR);
	dm_rect(&F, 1, (int32_t)Hh - 33, (int32_t)W - 2, 32, PANEL);
	p = put_u(buf, W); *p++ = ' ';
	p = put_u(p, Hh); *p++ = ' ';
	p = put_u(p, scale); *p = 0;
	dm_text(&F, 4, (int32_t)Hh - 31, 1, buf, 0xFF80E0FFu);
	buf[0] = 'E'; buf[1] = ':';
	p = put_u(buf + 2, nev); *p = 0;
	dm_text(&F, 4, (int32_t)Hh - 21, 1, buf, 0xFF80FFC0u);
	buf[0] = 'T'; buf[1] = ':';
	for (uint32_t i = 0; i < ntyped; i++) buf[2 + i] = typed[i];
	buf[2 + ntyped] = 0;
	dm_text(&F, 4, (int32_t)Hh - 11, 1, buf, 0xFFFFE080u);
	dm_line(&F, mx - 6, my, mx + 6, my, BORDER);
	dm_line(&F, mx, my - 6, mx, my + 6, BORDER);
}

int main(int argc, char **argv) {
	if (argc < 2) die("usage: g2b_guest SHM_PATH [oversize|badscale]", 2);
	int oversize = argc > 2 && streq(argv[2], "oversize");
	int badscale = argc > 2 && streq(argv[2], "badscale");
	if (argc > 2 && !oversize && !badscale) die("unknown mode", 2);
	long fd;
	uint32_t seq = 0;
	dmfb_event e;
	uint32_t *fb = dmg_map(argv[1], &fd, &max_w, &max_h);
	dmg_initial_req(&W, &Hh, &scale);
	if (W < 40 || Hh < 40 || W > max_w || Hh > max_h) die("initial size out of range", 3);
	mx = (int32_t)(W / 2u);
	my = (int32_t)(Hh / 2u);
	draw_scene(fb);
	set_frame_scale(scale);
	set_frame(W, Hh, W * 4, 0);
	publish(++seq);
	for (;;) {
		if (!dmg_next_event(&e)) { sleep_ms(1); continue; }
		if (e.type == DMFB_EV_CLOSE) dmg_exit(0);
		nev++;
		uint32_t ndirty = 0;
		if (e.type == DMFB_EV_RESIZE) {
			if (oversize) {
				set_frame_scale(scale);
				set_frame(max_w + 16, max_h + 16, (max_w + 16) * 4, 0);
				publish(++seq);
				sleep_ms(100);
				dmg_exit(0);
			}
			if (badscale) {
				set_frame_scale(500);
				set_frame((uint32_t)e.x, (uint32_t)e.y, (uint32_t)e.x * 4, 0);
				publish(++seq);
				sleep_ms(100);
				dmg_exit(0);
			}
			if (e.x < 40 || e.y < 40 || (uint32_t)e.x > max_w || (uint32_t)e.y > max_h) die("resize out of bounds", 3);
			if ((uint32_t)e.x == W && (uint32_t)e.y == Hh) {
				ndirty = 1;
				H->dirty[0] = (dmfb_rect){1, Hh - 33, W - 2, 32}; /* proves s.scale != b->scale triggers full copy */
			}
			W = (uint32_t)e.x;
			Hh = (uint32_t)e.y;
			scale = e.code ? e.code : DMFB_SCALE_1X;
			if (mx >= (int32_t)W) mx = (int32_t)W - 1;
			if (my >= (int32_t)Hh) my = (int32_t)Hh - 1;
		} else if (e.type >= DMFB_EV_MOUSE_MOVE && e.type <= DMFB_EV_MOUSE_DRAG) {
			mx = e.x;
			my = e.y;
		} else if (e.type == DMFB_EV_TEXT && ntyped < 24) {
			uint32_t c = e.code;
			if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' || c == '-' || c == ':' || c == ' ') typed[ntyped++] = (char)c;
		}
		draw_scene(fb);
		set_frame_scale(scale);
		set_frame(W, Hh, W * 4, ndirty);
		publish(++seq);
	}
}
