// SPDX-License-Identifier: GPL-3.0-only
// dmfb: shared-memory framebuffer protocol v1 between a guest (untrusted writer) and the host bridge.
// Freestanding: stdint/stddef only. The guest writes the frame fields, the bridge writes config and acks.
#ifndef DMFB_H
#define DMFB_H
#include <stddef.h>
#include <stdint.h>

#define DMFB_MAGIC 0x42464D44u /* "DMFB" little-endian */
#define DMFB_VERSION 1u
#define DMFB_FORMAT_BGRA8_PREMUL 1u /* bytes B,G,R,A; colour channels premultiplied by A */
#define DMFB_HEADER_BYTES 16384u    /* also the framebuffer offset: a multiple of every host page size */
#define DMFB_MAX_DIM 4096u
#define DMFB_MAX_FB_BYTES (64u * 1024u * 1024u)
#define DMFB_MAX_DIRTY 16u
#define DMFB_RING_CAPACITY 64u

typedef struct { uint32_t x, y, w, h; } dmfb_rect;
// Input event, written by the bridge into the ring (guest consumes). Layout fixed now, unused for now.
typedef struct { uint32_t type, flags; int32_t x, y; uint32_t code, mods; uint64_t time_ns; } dmfb_event;

typedef struct {
	uint32_t magic, version, header_bytes, format;          /* 0..15   bridge */
	uint32_t max_width, max_height, fb_offset, ring_offset; /* 16..31  bridge */
	uint64_t map_bytes;                                     /* 32      bridge */
	uint32_t ring_capacity, ring_entry_bytes;               /* 40..47  bridge */
	uint8_t pad0[16];                                       /* 48..63 */
	uint32_t width, height, stride, frame_format;           /* 64..79  guest */
	uint32_t dirty_count, flags;                            /* 80..87  guest */
	uint64_t seq_ready;                                     /* 88      guest, release-store after the pixels */
	uint64_t seq_ack;                                       /* 96      bridge, last accepted frame */
	uint32_t rejects;                                       /* 104     bridge, count of rejected frames */
	uint8_t pad1[20];                                       /* 108..127 */
	dmfb_rect dirty[DMFB_MAX_DIRTY];                        /* 128..383 guest */
	uint8_t pad2[128];                                      /* 384..511 */
	uint32_t ring_head, ring_tail;                          /* 512..519 head: bridge writes, tail: guest */
	uint8_t pad3[56];                                       /* 520..575 */
	dmfb_event ring[DMFB_RING_CAPACITY];                    /* 576..2623 */
} dmfb_header;

_Static_assert(offsetof(dmfb_header, width) == 64, "layout");
_Static_assert(offsetof(dmfb_header, seq_ready) == 88, "layout");
_Static_assert(offsetof(dmfb_header, dirty) == 128, "layout");
_Static_assert(offsetof(dmfb_header, ring_head) == 512, "layout");
_Static_assert(offsetof(dmfb_header, ring) == 576, "layout");
_Static_assert(sizeof(dmfb_event) == 32, "layout");
_Static_assert(sizeof(dmfb_header) == 2624, "layout");

// The bridge's own copy of the configuration it wrote; the mapped header is never trusted for sizes.
typedef struct {
	uint32_t magic, version, header_bytes, format, max_width, max_height, fb_offset, ring_offset;
	uint32_t ring_capacity, ring_entry_bytes;
	uint64_t map_bytes;
} dmfb_cfg;

// One consistent read of the guest-written fields; everything after this uses only the copy.
typedef struct { uint32_t width, height, stride, dirty_count; dmfb_rect dirty[DMFB_MAX_DIRTY]; } dmfb_snap;

// Each field is read exactly once (volatile) so a racing guest cannot change a value between check and use.
#define DMFB_RD(f) (*(volatile const __typeof__(h->f) *)&h->f)
#define DMFB_FAIL(msg) do { *why = msg; return 0; } while (0)
#define DMFB_SAME(f, msg) do { if (DMFB_RD(f) != cfg->f) DMFB_FAIL(msg); } while (0)

// Returns 1 and fills *out when the frame fields are safe to use against cfg->map_bytes, else 0 and *why.
static inline int dmfb_check(const dmfb_header *h, const dmfb_cfg *cfg, dmfb_snap *out, const char **why) {
	uint32_t i, fmt;
	uint64_t cap;
	if (DMFB_RD(magic) != cfg->magic) DMFB_FAIL("header magic changed");
	if (DMFB_RD(version) != cfg->version) DMFB_FAIL("header version mismatch");
	DMFB_SAME(header_bytes, "header field header_bytes changed");
	DMFB_SAME(format, "header field format changed");
	DMFB_SAME(max_width, "header field max_width changed");
	DMFB_SAME(max_height, "header field max_height changed");
	DMFB_SAME(fb_offset, "header field fb_offset changed");
	DMFB_SAME(ring_offset, "header field ring_offset changed");
	DMFB_SAME(map_bytes, "header field map_bytes changed");
	DMFB_SAME(ring_capacity, "header field ring_capacity changed");
	DMFB_SAME(ring_entry_bytes, "header field ring_entry_bytes changed");
	out->width = DMFB_RD(width);
	out->height = DMFB_RD(height);
	out->stride = DMFB_RD(stride);
	out->dirty_count = DMFB_RD(dirty_count);
	fmt = DMFB_RD(frame_format);
	if (fmt != DMFB_FORMAT_BGRA8_PREMUL) DMFB_FAIL("unsupported pixel format");
	if (out->width < 1 || out->width > cfg->max_width) DMFB_FAIL("width out of range");
	if (out->height < 1 || out->height > cfg->max_height) DMFB_FAIL("height out of range");
	if (out->stride % 4 != 0) DMFB_FAIL("stride not a multiple of 4");
	if ((uint64_t)out->stride < (uint64_t)out->width * 4) DMFB_FAIL("stride too small");
	cap = cfg->map_bytes - cfg->fb_offset;
	if ((uint64_t)out->stride * out->height > cap) DMFB_FAIL("frame exceeds mapping");
	if (out->dirty_count > DMFB_MAX_DIRTY) DMFB_FAIL("dirty rect count too large");
	for (i = 0; i < out->dirty_count; i++) {
		dmfb_rect r;
		r.x = DMFB_RD(dirty[i].x);
		r.y = DMFB_RD(dirty[i].y);
		r.w = DMFB_RD(dirty[i].w);
		r.h = DMFB_RD(dirty[i].h);
		if (r.w < 1 || r.h < 1 || r.x >= out->width || r.y >= out->height || r.w > out->width - r.x ||
		    r.h > out->height - r.y)
			DMFB_FAIL("dirty rect outside frame");
		out->dirty[i] = r;
	}
	return 1;
}
#endif
