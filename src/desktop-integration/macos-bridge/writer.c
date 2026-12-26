// SPDX-License-Identifier: GPL-3.0-only
// dmac-gui-writer: guest-side dmfb writer, raw BSD syscalls only, imports nothing (usage: PROVENANCE.md).
// Built with -DDMW_HOSTILE it publishes one good frame, then the bad one named by argv[2].
#define DMG_NAME "dmac-gui-writer: "
#include "dmfb_guest.h"

static uint32_t pattern(uint32_t x, uint32_t y, uint32_t w, uint32_t h) {
	if (x == 0 || y == 0 || x == w - 1 || y == h - 1) return 0xFFFFFF00u; /* A,R,G,B = FF,FF,FF,00 */
	if (y < h / 2) return 0xFF000000u | (x * 255 / (w - 1)) << 16 | (y * 255 / (h / 2 - 1)) << 8 | 128u;
	if (x < w / 2) return ((x / 8 + y / 8) & 1) ? 0xFFC81E1Eu : 0xFF1E1EC8u;
	return 0x80804000u; /* premultiplied: A=128 over straight (255,128,0) */
}

static void fill(uint32_t *fb, uint32_t stride_px, uint32_t w, uint32_t h) {
	for (uint32_t y = 0; y < h; y++)
		for (uint32_t x = 0; x < w; x++) fb[y * stride_px + x] = pattern(x, y, w, h);
}
#ifndef DMW_HOSTILE
static void paint(uint32_t *fb, uint32_t stride_px, uint32_t x0, uint32_t y0, uint32_t n, uint32_t m, uint32_t argb) {
	for (uint32_t y = y0; y < y0 + m; y++)
		for (uint32_t x = x0; x < x0 + n; x++) fb[y * stride_px + x] = argb;
}

#endif
#ifndef DMW_HOSTILE
static uint64_t seq;
#endif

int main(int argc, char **argv) {
	if (argc < 2) die("usage: writer SHM_PATH [small|CASE]", 2);
	long fd;
	uint32_t W, Hh;
	uint32_t *fb = dmg_map(argv[1], &fd, &W, &Hh);
	uint32_t stride_px = W;

#ifdef DMW_HOSTILE
	const char *c = argc > 2 ? argv[2] : "";
	set_frame(W, Hh, W * 4, 0);
	fill(fb, stride_px, W, Hh);
	publish(streq(c, "seq_back") || streq(c, "seq_equal") ? 5 : 1);
	set_frame(W, Hh, W * 4, 0);
	uint64_t next = 2;
	if (streq(c, "version")) H->version = 2;
	else if (streq(c, "magic")) H->magic = 0;
	else if (streq(c, "cfg_map_bytes")) H->map_bytes = 1ull << 40;
	else if (streq(c, "format")) H->frame_format = 2;
	else if (streq(c, "zero_w")) H->width = 0;
	else if (streq(c, "huge_w")) H->width = 0xFFFFFFFFu;
	else if (streq(c, "huge_h")) H->height = 0xFFFFFFFFu;
	else if (streq(c, "stride_small")) H->stride = W * 4 - 4;
	else if (streq(c, "stride_unaligned")) H->stride = W * 4 + 2;
	else if (streq(c, "stride_overflow")) H->stride = 0x80000000u; /* times height is 0 mod 2^32 */
	else if (streq(c, "dirty_count")) H->dirty_count = 17;
	else if (streq(c, "dirty_oob")) H->dirty_count = 1, H->dirty[0] = (dmfb_rect){W, 0, 1, 1};
	else if (streq(c, "dirty_overflow")) H->dirty_count = 1, H->dirty[0] = (dmfb_rect){0xFFFFFFF0u, 0, 0x20, 1};
	else if (streq(c, "dirty_wrap")) H->dirty_count = 1, H->dirty[0] = (dmfb_rect){10, 0, 0xFFFFFFFFu, 1};
	else if (streq(c, "dirty_big")) H->dirty_count = 1, H->dirty[0] = (dmfb_rect){0, 0, W + 1, 1};
	else if (streq(c, "stride_slack")) H->stride = W * 4 + 36; /* product lies between the cap and map_bytes */
	else if (streq(c, "dirty_h_over")) H->dirty_count = 1, H->dirty[0] = (dmfb_rect){5, Hh - 1, 1, 2};
	else if (streq(c, "dirty_zero_w")) H->dirty_count = 1, H->dirty[0] = (dmfb_rect){5, 5, 0, 1};
	else if (streq(c, "dirty_zero_h")) H->dirty_count = 1, H->dirty[0] = (dmfb_rect){5, 5, 1, 0};
	else if (streq(c, "reject_flood")) { /* 250 distinct bad frames */
		H->frame_format = 2;
		for (next = 2; next < 251; next++) publish(next);
		next = 251;
	} else if (streq(c, "seq_back")) next = 3;
	else if (streq(c, "seq_equal")) { /* 5 ok, 3 rejected, 5 again: accepted, equal to the last accepted is not backwards */
		publish(3);
		next = 5;
	} else if (streq(c, "truncate")) {
		sc6(SYS_ftruncate, fd, 0, 0, 0, 0, 0);
		sleep_ms(300); /* our own mapping is dead now: touch nothing */
		sc6(SYS_exit, 0, 0, 0, 0, 0, 0);
	}
	else die("unknown hostile case", 2);
	publish(next);
	sc6(SYS_exit, 0, 0, 0, 0, 0, 0);
#else
	int small = argc > 2 && streq(argv[2], "small");
	uint32_t w = small ? W / 2 : W, h = small ? Hh / 2 : Hh;
	set_frame(w, h, W * 4, 0); /* frame 1: full redraw (no dirty rects); stride stays the mapping's row pitch */
	fill(fb, stride_px, w, h);
	publish(++seq);
	paint(fb, stride_px, 20, 20, 16, 16, 0xFFFF00FFu); /* frame 2: the maximum 16 dirty rects, one flush to the corner */
	paint(fb, stride_px, w - 4, h - 4, 4, 4, 0xFF123456u);
	set_frame(w, h, W * 4, DMFB_MAX_DIRTY);
	H->dirty[0] = (dmfb_rect){20, 20, 16, 16};
	for (uint32_t i = 1; i < 15; i++) H->dirty[i] = (dmfb_rect){i, 1, 1, 1}; /* unchanged pixels */
	H->dirty[15] = (dmfb_rect){w - 4, h - 4, 4, 4};
	publish(++seq);
	paint(fb, stride_px, 100, 30, 16, 16, 0xFF00FF00u); /* frame 3: change outside the declared rect */
	set_frame(w, h, W * 4, 1);
	H->dirty[0] = (dmfb_rect){1, 1, 1, 1};
	publish(++seq);
	sc6(SYS_exit, 0, 0, 0, 0, 0, 0);
#endif
	return 0;
}
