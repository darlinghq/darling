// SPDX-License-Identifier: GPL-3.0-only
// g1_guest: draws the G1a scene (spec: check_g1.py) with dmdraw.h into the dmfb mapping, three frames.
#define DMG_NAME "g1-guest: "
#include "dmdraw.h"
#include "dmfb_guest.h"

#define WHITE 0xFFFFFFFFu

static void frame1(dm_fb *f) {
	dm_clear(f, 0xFF202428u);
	dm_rect(f, 16, 16, 96, 64, 0xFFC03030u);
	dm_rect(f, 64, 48, 96, 64, 0xFF3050C0u);
	dm_rect(f, 40, 32, 80, 64, 0x80804000u);
	dm_circle(f, 192, 64, 40, 0xFF20A040u);
	dm_circle(f, 210, 84, 24, 0x80004080u);
	dm_line(f, 8, 100, 120, 100, WHITE);
	dm_line(f, 8, 104, 8, 180, WHITE);
	dm_line(f, 16, 108, 80, 172, WHITE);
	dm_line(f, 90, 116, 250, 131, 0xFFFFFF00u);
	dm_line(f, 100, 120, 112, 180, 0xFF00FFFFu);
	dm_line(f, 250, 186, 130, 150, 0xFFFF00FFu);
	dm_line(f, 120, 184, 76, 140, 0xFFFF8000u);
	dm_outline(f, 0, 0, 256, 192, 0xFFFFD000u);
	dm_text(f, 8, 5, 1, "DARLING G1 0123", WHITE);
	dm_text(f, 8, 120, 2, "DARLING G1 0123", WHITE);
	dm_text(f, 8, 179, 1, "0123456789 ABCDEFGHIJKLM", WHITE);
	dm_text(f, 154, 179, 1, "NOPQRSTUVWXYZ.-:", WHITE);
}

#ifdef __aarch64__
// After the real frame 1, publish one bad frame named by the case and exit (the bridge must keep frame 1).
static void hostile(const char *c, long fd, uint32_t W, uint32_t Hh, uint64_t seq) {
	set_frame(W, Hh, W * 4, 0);
	uint64_t next = seq + 1;
	if (streq(c, "stride_small")) H->stride = W * 4 - 4;
	else if (streq(c, "seq_back")) next = 3;
	else if (streq(c, "truncate")) {
		sc6(SYS_ftruncate, fd, 0, 0, 0, 0, 0);
		sleep_ms(300); /* our mapping is dead now: touch nothing */
		dmg_exit(0);
	} else die("unknown hostile case", 2);
	publish(next);
	dmg_exit(0);
}
#endif

int main(int argc, char **argv) {
	if (argc < 2) die("usage: g1_guest SHM_PATH [stride_small|seq_back|truncate]", 2);
	long fd;
	uint32_t W, Hh;
	uint32_t *fb = dmg_map(argv[1], &fd, &W, &Hh);
	if (W != 256 || Hh != 192) die("the G1a scene needs a 256x192 frame", 3);
	dm_fb f = {fb, W, W, Hh};
	uint64_t seq = argc > 2 && streq(argv[2], "seq_back") ? 4 : 0; /* seq_back needs a high first sequence */

	set_frame(W, Hh, W * 4, 0); /* frame 1: everything, no dirty rects means a full redraw */
	frame1(&f);
	publish(++seq);
#ifdef __aarch64__
	if (argc > 2) hostile(argv[2], fd, W, Hh, seq);
#endif

	dm_text(&f, 60, 160, 2, "G1 DIRTY 42", 0xFF80FF80u); /* frame 2: two text boxes, declared exactly */
	dm_text(&f, 200, 172, 1, "DONE", 0xFFFF8080u);
	set_frame(W, Hh, W * 4, 2);
	H->dirty[0] = (dmfb_rect){60, 160, 130, 14};
	H->dirty[1] = (dmfb_rect){200, 172, 23, 7};
	publish(++seq);

	dm_rect(&f, 100, 30, 16, 16, 0xFF00FF00u); /* frame 3: a change outside the declared rect must not show */
	set_frame(W, Hh, W * 4, 1);
	H->dirty[0] = (dmfb_rect){1, 1, 1, 1};
	publish(++seq);
	dmg_exit(0);
	return 0;
}
