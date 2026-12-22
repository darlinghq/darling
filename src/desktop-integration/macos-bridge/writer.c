// SPDX-License-Identifier: GPL-3.0-only
// dmac-gui-writer: guest-side dmfb writer, raw BSD syscalls only, imports nothing (usage: PROVENANCE.md).
// Built with -DDMW_HOSTILE it publishes one good frame, then the bad one named by argv[2].
#include "dmfb.h"

static inline long sc6(long n, long a, long b, long c, long d, long e, long f) {
	register long x16 __asm__("x16") = n;
	register long x0 __asm__("x0") = a, x1 __asm__("x1") = b, x2 __asm__("x2") = c;
	register long x3 __asm__("x3") = d, x4 __asm__("x4") = e, x5 __asm__("x5") = f;
	__asm__ volatile("svc #0x80\n\tb.cc 1f\n\tneg x0, x0\n1:"
			 : "+r"(x0), "+r"(x1)
			 : "r"(x16), "r"(x2), "r"(x3), "r"(x4), "r"(x5)
			 : "memory", "cc");
	return x0;
}
#define SYS_exit 1
#define SYS_write 4
#define SYS_open 5
#define SYS_select 93
#define SYS_ftruncate 201
#define SYS_mmap 197
#define SYS_munmap 73

static void say(const char *s) {
	long n = 0;
	while (s[n]) n++;
	sc6(SYS_write, 2, (long)s, n, 0, 0, 0);
}
static void die(const char *s, int code) {
	say("dmac-gui-writer: ");
	say(s);
	say("\n");
	sc6(SYS_exit, code, 0, 0, 0, 0, 0);
	for (;;) {}
}
static void sleep_ms(long ms) {
	long tv[2] = {0, ms * 1000};
	sc6(SYS_select, 0, 0, 0, 0, (long)tv, 0);
}
static int streq(const char *a, const char *b) {
	while (*a && *a == *b) a++, b++;
	return *a == *b;
}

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
static dmfb_header *H;
#ifndef DMW_HOSTILE
static uint64_t seq;
#endif

// Release-store the sequence after the pixels and header fields, then wait (bounded) for the ack or a reject.
static void publish(uint64_t s) {
	uint64_t ack;
	uint32_t rej = __atomic_load_n(&H->rejects, __ATOMIC_ACQUIRE);
	__atomic_store_n(&H->seq_ready, s, __ATOMIC_RELEASE);
	for (int i = 0; i < 2000; i++) {
		ack = __atomic_load_n(&H->seq_ack, __ATOMIC_ACQUIRE);
		if (ack == s || __atomic_load_n(&H->rejects, __ATOMIC_ACQUIRE) != rej) return;
		sleep_ms(1);
	}
#ifndef DMW_HOSTILE
	die("timed out waiting for the bridge", 6);
#endif
}

static void set_frame(uint32_t w, uint32_t h, uint32_t stride, uint32_t ndirty) {
	H->width = w;
	H->height = h;
	H->stride = stride;
	H->frame_format = DMFB_FORMAT_BGRA8_PREMUL;
	H->dirty_count = ndirty;
}

int main(int argc, char **argv) {
	if (argc < 2) die("usage: writer SHM_PATH [small|CASE]", 2);
	long fd = sc6(SYS_open, (long)argv[1], 2 /* O_RDWR */, 0, 0, 0, 0);
	if (fd < 0) die("open failed", 3);
	long m = sc6(SYS_mmap, 0, DMFB_HEADER_BYTES, 3, 1 /* MAP_SHARED */, fd, 0);
	if ((unsigned long)m > (unsigned long)-4096) die("mmap of the header failed", 3);
	dmfb_header *hd = (dmfb_header *)m;
	if (hd->magic != DMFB_MAGIC || hd->version != DMFB_VERSION || hd->format != DMFB_FORMAT_BGRA8_PREMUL)
		die("not a dmfb v1 BGRA8 premultiplied file", 3);
	uint64_t map_bytes = hd->map_bytes;
	uint32_t W = hd->max_width, Hh = hd->max_height;
	if (map_bytes < DMFB_HEADER_BYTES + (uint64_t)W * Hh * 4) die("mapping smaller than the frame", 3);
	sc6(SYS_munmap, (long)hd, DMFB_HEADER_BYTES, 0, 0, 0, 0); // the header-only mapping is not used again
	m = sc6(SYS_mmap, 0, (long)map_bytes, 3, 1, fd, 0);
	if ((unsigned long)m > (unsigned long)-4096) die("mmap failed", 3);
	H = (dmfb_header *)m;
	uint32_t *fb = (uint32_t *)((char *)m + DMFB_HEADER_BYTES);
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
