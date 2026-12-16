// SPDX-License-Identifier: GPL-3.0-only
// Pins the dmfb v1 wire layout with literal numbers, so a header edit that moves a field fails here.
#include <stdio.h>
#include "dmfb.h"

#define CHK(expr, want) do { size_t g = (size_t)(expr); if (g != (want)) { printf("FAIL %s = %zu, want %zu\n", #expr, g, (size_t)(want)); bad++; } } while (0)

int main(void) {
	int bad = 0;
	CHK(offsetof(dmfb_header, magic), 0);
	CHK(offsetof(dmfb_header, max_width), 16);
	CHK(offsetof(dmfb_header, map_bytes), 32);
	CHK(offsetof(dmfb_header, ring_capacity), 40);
	CHK(offsetof(dmfb_header, req_width), 48);
	CHK(offsetof(dmfb_header, req_height), 52);
	CHK(offsetof(dmfb_header, req_scale), 56);
	CHK(offsetof(dmfb_header, width), 64);
	CHK(offsetof(dmfb_header, frame_format), 76);
	CHK(offsetof(dmfb_header, dirty_count), 80);
	CHK(offsetof(dmfb_header, seq_ready), 88);
	CHK(offsetof(dmfb_header, seq_ack), 96);
	CHK(offsetof(dmfb_header, rejects), 104);
	CHK(offsetof(dmfb_header, frame_scale), 108);
	CHK(offsetof(dmfb_header, dirty), 128);
	CHK(sizeof(dmfb_rect), 16);
	CHK(offsetof(dmfb_header, ring_head), 512);
	CHK(offsetof(dmfb_header, ring_tail), 516);
	CHK(offsetof(dmfb_header, ring_dropped), 520);
	CHK(offsetof(dmfb_header, ring), 576);
	CHK(sizeof(dmfb_event), 32);
	CHK(offsetof(dmfb_event, time_ns), 24);
	CHK(sizeof(dmfb_header), 2624);
	CHK(DMFB_MAGIC, 0x42464D44u);
	CHK(DMFB_VERSION, 1);
	CHK(DMFB_HEADER_BYTES, 16384);
	CHK(DMFB_MAX_DIRTY, 16);
	CHK(DMFB_RING_CAPACITY, 64);
	CHK(DMFB_SCALE_1X, 100);
	CHK(DMFB_SCALE_MIN, 50);
	CHK(DMFB_SCALE_MAX, 400);
	CHK(DMFB_EV_MOUSE_MOVE, 1);
	CHK(DMFB_EV_MOUSE_DRAG, 4);
	CHK(DMFB_EV_KEY_DOWN, 6);
	CHK(DMFB_EV_TEXT, 8);
	CHK(DMFB_EV_CLOSE, 10);
	CHK(DMFB_EV_RESIZE, 11);
	CHK(DMFB_MOD_SHIFT | DMFB_MOD_CTRL << 8 | DMFB_MOD_ALT << 16 | DMFB_MOD_CMD << 24, 0x08040201);
	CHK(DMFB_MOD_CAPS, 16);
	CHK(DMFB_EVF_REPEAT | DMFB_EVF_INSIDE << 4, 0x21);
	if (!bad) puts("  ok: dmfb v1 layout pinned");
	return bad != 0;
}
