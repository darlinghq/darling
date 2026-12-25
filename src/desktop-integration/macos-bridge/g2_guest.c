// SPDX-License-Identifier: GPL-3.0-only
// g2_guest: reactive G2 guest (spec: check_g2.py). Redraws after every input event it reads from the dmfb ring.
// Usage: g2_guest SHM_PATH [slow|badtail]. A close event ends it with exit 0.
#define DMG_NAME "g2-guest: "
#include "dmdraw.h"
#include "dmfb_guest.h"

#define BG 0xFF101418u
#define PANEL 0xFF202830u

static dm_fb F;
static uint32_t W, Hh, nev, nlog;
static int32_t mx = 128, my = 96;
static uint32_t buttons;
static char log_[4][32], typed[48];
static uint32_t ntyped;

static char *put_u(char *p, uint32_t v) {
	char t[12];
	int n = 0;
	do t[n++] = (char)('0' + v % 10); while ((v /= 10) != 0);
	while (n) *p++ = t[--n];
	return p;
}

static char *put_i(char *p, int32_t v) {
	if (v < 0) { *p++ = '-'; return put_u(p, 0u - (uint32_t)v); }
	return put_u(p, (uint32_t)v);
}

static void note(const dmfb_event *e) {
	static const char *const tn[] = {"??", "MV", "DN", "UP", "DR", "SC", "KD", "KU", "TX", "FO", "CL"};
	char *p = log_[nlog++ % 4];
	const char *t = tn[e->type <= DMFB_EV_CLOSE ? e->type : 0];
	*p++ = t[0]; *p++ = t[1]; *p++ = ' ';
	p = put_i(p, e->x); *p++ = ' ';
	p = put_i(p, e->y); *p++ = ' ';
	p = put_u(p, e->code);
	*p = 0;
}

static uint32_t pad_colour(void) {
	return 0xFF000000u | ((buttons & 1 ? 0xC0u : 0x40u) << 16) | ((buttons & 2 ? 0xC0u : 0x40u) << 8) | (buttons & 4 ? 0xC0u : 0x40u);
}

static dmfb_rect cross_box(void) {
	int32_t x0 = mx - 8 < 0 ? 0 : mx - 8, y0 = my - 8 < 0 ? 0 : my - 8;
	int32_t x1 = mx + 9 > (int32_t)W ? (int32_t)W : mx + 9, y1 = my + 9 > (int32_t)Hh ? (int32_t)Hh : my + 9;
	return (dmfb_rect){(uint32_t)x0, (uint32_t)y0, (uint32_t)(x1 - x0), (uint32_t)(y1 - y0)};
}

// Erases the old crosshair box, redraws the panel, then draws the crosshair on top.
static void draw(dmfb_rect old) {
	char line[16], *p;
	dm_rect(&F, (int32_t)old.x, (int32_t)old.y, (int32_t)old.w, (int32_t)old.h, BG);
	dm_rect(&F, 0, 128, 256, 64, PANEL);
	uint32_t n = nlog < 4 ? nlog : 4;
	for (uint32_t i = 0; i < n; i++) dm_text(&F, 4, 132 + 10 * (int32_t)i, 1, log_[(nlog - n + i) % 4], 0xFFC0FFC0u);
	dm_rect(&F, 200, 132, 48, 20, pad_colour());
	dm_text(&F, 4, 172, 1, "T:", 0xFFFFE080u);
	typed[ntyped] = 0;
	dm_text(&F, 16, 172, 1, typed, 0xFFFFE080u);
	p = put_u(line, nev);
	*p = 0;
	dm_text(&F, 4, 182, 1, "E:", 0xFF80C0FFu);
	dm_text(&F, 16, 182, 1, line, 0xFF80C0FFu);
	uint32_t c = buttons & 7 ? pad_colour() : 0xFFFFFFFFu;
	dm_line(&F, mx - 8, my, mx + 8, my, c);
	dm_line(&F, mx, my - 8, mx, my + 8, c);
}

static void apply(const dmfb_event *e) {
	nev++;
	note(e);
	if (e->type >= DMFB_EV_MOUSE_MOVE && e->type <= DMFB_EV_MOUSE_DRAG) { mx = e->x; my = e->y; }
	if (e->type == DMFB_EV_MOUSE_DOWN && e->code < 3) buttons |= 1u << e->code;
	if (e->type == DMFB_EV_MOUSE_UP && e->code < 3) buttons &= ~(1u << e->code);
	if (e->type == DMFB_EV_TEXT && ntyped < 40) {
		uint32_t c = e->code;
		if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' || c == '-' || c == ':' || c == ' ') typed[ntyped++] = (char)c;
	}
}

int main(int argc, char **argv) {
	if (argc < 2) die("usage: g2_guest SHM_PATH [slow|badtail]", 2);
	long fd;
	uint32_t seq = 0;
	dmfb_event e;
	uint32_t *fb = dmg_map(argv[1], &fd, &W, &Hh);
	if (W != 256 || Hh != 192) die("the G2 scene needs a 256x192 frame", 3);
	int slow = argc > 2 && streq(argv[2], "slow"), badtail = argc > 2 && streq(argv[2], "badtail");
	if (argc > 2 && !slow && !badtail) die("unknown mode", 2);
	F = (dm_fb){fb, W, W, Hh};
	dm_clear(&F, BG);
	draw(cross_box());
	set_frame(W, Hh, W * 4, 0); /* frame 1: everything */
	publish(++seq);
	if (slow) sleep_ms(300); /* lets the bridge fill the ring */
	for (;;) {
		if (!dmg_next_event(&e)) { sleep_ms(1); continue; }
		if (e.type == DMFB_EV_CLOSE) dmg_exit(0);
		dmfb_rect old = cross_box();
		apply(&e);
		draw(old);
		set_frame(W, Hh, W * 4, 3);
		set_dirty(0, old);
		set_dirty(1, cross_box());
		set_dirty(2, (dmfb_rect){0, 128, 256, 64});
		if (badtail) {
			*(volatile uint32_t *)&H->ring_tail = dmfb_le32(0x7FFF0000u); /* hostile: a tail the bridge must refuse */
			publish(++seq);
			sleep_ms(300); /* stay alive until the bridge has refused the next push */
			dmg_exit(0);
		}
		publish(++seq);
	}
}
