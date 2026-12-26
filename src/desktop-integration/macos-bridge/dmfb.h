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
#define DMFB_SCALE_1X 100u
#define DMFB_SCALE_MIN 50u
#define DMFB_SCALE_MAX 400u

typedef struct { uint32_t x, y, w, h; } dmfb_rect;
// Input event, written by the bridge into the ring (guest consumes). x,y: frame pixels, top-left origin; scroll
// units for DMFB_EV_SCROLL. code: raw key code, Unicode scalar (text), button number, or 1/0 for focus gained/lost.
typedef struct { uint32_t type, flags; int32_t x, y; uint32_t code, mods; uint64_t time_ns; } dmfb_event;

#define DMFB_EV_MOUSE_MOVE 1u
#define DMFB_EV_MOUSE_DOWN 2u
#define DMFB_EV_MOUSE_UP 3u
#define DMFB_EV_MOUSE_DRAG 4u
#define DMFB_EV_SCROLL 5u
#define DMFB_EV_KEY_DOWN 6u
#define DMFB_EV_KEY_UP 7u
#define DMFB_EV_TEXT 8u
#define DMFB_EV_FOCUS 9u
#define DMFB_EV_CLOSE 10u
#define DMFB_EV_RESIZE 11u /* x,y: requested frame pixels; code: backing scale * 100 */
#define DMFB_EVF_REPEAT 1u /* flags: key auto-repeat */
#define DMFB_EVF_INSIDE 2u /* flags: the pointer was inside the frame before clamping */
#define DMFB_MOD_SHIFT 1u
#define DMFB_MOD_CTRL 2u
#define DMFB_MOD_ALT 4u
#define DMFB_MOD_CMD 8u
#define DMFB_MOD_CAPS 16u

typedef struct {
	uint32_t magic, version, header_bytes, format;          /* 0..15   bridge */
	uint32_t max_width, max_height, fb_offset, ring_offset; /* 16..31  bridge */
	uint64_t map_bytes;                                     /* 32      bridge */
	uint32_t ring_capacity, ring_entry_bytes;               /* 40..47  bridge */
	uint32_t req_width, req_height, req_scale;              /* 48..59  bridge: requested pixel size & scale*100 */
	uint8_t pad0[4];                                        /* 60..63 */
	uint32_t width, height, stride, frame_format;           /* 64..79  guest */
	uint32_t dirty_count, flags;                            /* 80..87  guest */
	uint64_t seq_ready;                                     /* 88      guest, release-store after the pixels */
	uint64_t seq_ack;                                       /* 96      bridge, last accepted frame */
	uint32_t rejects;                                       /* 104     bridge, count of rejected frames */
	uint32_t frame_scale;                                   /* 108     guest: backing scale*100, 0 means 100 (v1) */
	uint8_t pad1[16];                                       /* 112..127 */
	dmfb_rect dirty[DMFB_MAX_DIRTY];                        /* 128..383 guest */
	uint8_t pad2[128];                                      /* 384..511 */
	uint32_t ring_head, ring_tail;                          /* 512..519 head: bridge writes, tail: guest */
	uint32_t ring_dropped;                                  /* 520     bridge, events dropped on a full ring */
	uint8_t pad3[52];                                       /* 524..575 */
	dmfb_event ring[DMFB_RING_CAPACITY];                    /* 576..2623 */
} dmfb_header;

_Static_assert(offsetof(dmfb_header, map_bytes) == 32, "layout");
_Static_assert(offsetof(dmfb_header, ring_capacity) == 40, "layout");
_Static_assert(offsetof(dmfb_header, req_width) == 48, "layout");
_Static_assert(offsetof(dmfb_header, req_height) == 52, "layout");
_Static_assert(offsetof(dmfb_header, req_scale) == 56, "layout");
_Static_assert(offsetof(dmfb_header, width) == 64, "layout");
_Static_assert(offsetof(dmfb_header, seq_ready) == 88, "layout");
_Static_assert(offsetof(dmfb_header, seq_ack) == 96, "layout");
_Static_assert(offsetof(dmfb_header, rejects) == 104, "layout");
_Static_assert(offsetof(dmfb_header, frame_scale) == 108, "layout");
_Static_assert(offsetof(dmfb_header, dirty) == 128, "layout");
_Static_assert(offsetof(dmfb_header, ring_head) == 512, "layout");
_Static_assert(offsetof(dmfb_header, ring_tail) == 516, "layout");
_Static_assert(offsetof(dmfb_header, ring_dropped) == 520, "layout");
_Static_assert(offsetof(dmfb_header, ring) == 576, "layout");
_Static_assert(sizeof(dmfb_rect) == 16, "layout");
_Static_assert(offsetof(dmfb_event, x) == 8, "layout");
_Static_assert(offsetof(dmfb_event, y) == 12, "layout");
_Static_assert(offsetof(dmfb_event, code) == 16, "layout");
_Static_assert(offsetof(dmfb_event, mods) == 20, "layout");
_Static_assert(offsetof(dmfb_event, time_ns) == 24, "layout");
_Static_assert(sizeof(dmfb_event) == 32, "layout");
_Static_assert(sizeof(dmfb_header) == 2624, "layout");

// Wire scalars are little-endian on all architectures.
#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
static inline uint32_t dmfb_le32(uint32_t v) { return __builtin_bswap32(v); }
static inline uint64_t dmfb_le64(uint64_t v) { return __builtin_bswap64(v); }
#else
static inline uint32_t dmfb_le32(uint32_t v) { return v; }
static inline uint64_t dmfb_le64(uint64_t v) { return v; }
#endif

// The bridge's own copy of the configuration it wrote; the mapped header is never trusted for sizes.
typedef struct {
	uint32_t magic, version, header_bytes, format, max_width, max_height, fb_offset, ring_offset;
	uint32_t ring_capacity, ring_entry_bytes;
	uint64_t map_bytes;
} dmfb_cfg;

// One consistent read of the guest-written fields; everything after this uses only the copy.
typedef struct { uint32_t width, height, stride, dirty_count, scale; dmfb_rect dirty[DMFB_MAX_DIRTY]; } dmfb_snap;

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
	out->scale = DMFB_RD(frame_scale);
	if (out->scale == 0) out->scale = DMFB_SCALE_1X;
	else if (out->scale < DMFB_SCALE_MIN || out->scale > DMFB_SCALE_MAX) DMFB_FAIL("backing scale out of range");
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

// Event ring: free-running 32-bit counters, slot = counter % capacity. The bridge keeps its own head and counts
// (the mapping is guest-writable); the guest owns the tail but the bridge validates it before every push.
typedef struct { uint32_t head, delivered, dropped; } dmfb_ring_tx;

// Bridge side. Returns 1 pushed, 0 dropped (ring full, never overwrites), -1 the guest's tail is invalid.
static inline int dmfb_ring_push(dmfb_header *h, dmfb_ring_tx *tx, const dmfb_event *e) {
	uint32_t tail = __atomic_load_n(&h->ring_tail, __ATOMIC_ACQUIRE);
	if (tx->head - tail > DMFB_RING_CAPACITY) return -1;
	if (tx->head - tail == DMFB_RING_CAPACITY) {
		__atomic_store_n(&h->ring_dropped, ++tx->dropped, __ATOMIC_RELAXED);
		return 0;
	}
	h->ring[tx->head % DMFB_RING_CAPACITY] = *e;
	__atomic_store_n(&h->ring_head, ++tx->head, __ATOMIC_RELEASE);
	tx->delivered++;
	return 1;
}

// Guest side. Returns 1 and fills *e, 0 when empty, -1 when the bridge's head is impossible (head - tail > capacity).
#if defined(__ppc__) || defined(__powerpc__)
static inline uint32_t dmfb_ppc_load32_acq(const volatile uint32_t *p) {
	uint32_t v;
	__asm__ volatile("lwz %0, 0(%1)\n\tcmpw %0, %0\n\tbne- 1f\n1:\tisync" : "=r"(v) : "b"(p) : "cr0", "memory");
	return dmfb_le32(v);
}

static inline void dmfb_ppc_store32_rel(volatile uint32_t *p, uint32_t v) {
	uint32_t le = dmfb_le32(v);
	__asm__ volatile("lwsync\n\tstw %1, 0(%0)" : : "b"(p), "r"(le) : "memory");
}
#endif

static inline int dmfb_ring_pop(dmfb_header *h, dmfb_event *e) {
#if defined(__ppc__) || defined(__powerpc__)
	uint32_t head = dmfb_ppc_load32_acq(&h->ring_head);
	uint32_t tail = dmfb_le32(*(const volatile uint32_t *)&h->ring_tail);
	if (head - tail > DMFB_RING_CAPACITY) return -1;
	if (head == tail) return 0;
	const dmfb_event *s = &h->ring[tail % DMFB_RING_CAPACITY];
	e->type = dmfb_le32(s->type);
	e->flags = dmfb_le32(s->flags);
	e->x = (int32_t)dmfb_le32((uint32_t)s->x);
	e->y = (int32_t)dmfb_le32((uint32_t)s->y);
	e->code = dmfb_le32(s->code);
	e->mods = dmfb_le32(s->mods);
	e->time_ns = dmfb_le64(s->time_ns);
	dmfb_ppc_store32_rel(&h->ring_tail, tail + 1);
	return 1;
#else
	uint32_t head = __atomic_load_n(&h->ring_head, __ATOMIC_ACQUIRE);
	uint32_t tail = __atomic_load_n(&h->ring_tail, __ATOMIC_RELAXED);
	if (head - tail > DMFB_RING_CAPACITY) return -1;
	if (head == tail) return 0;
	const dmfb_event *s = &h->ring[tail % DMFB_RING_CAPACITY];
	e->type = s->type; e->flags = s->flags; e->x = s->x; e->y = s->y;
	e->code = s->code; e->mods = s->mods; e->time_ns = s->time_ns;
	__atomic_store_n(&h->ring_tail, tail + 1, __ATOMIC_RELEASE);
	return 1;
#endif
}
#endif
