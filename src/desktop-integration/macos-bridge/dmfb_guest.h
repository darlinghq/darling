// SPDX-License-Identifier: GPL-3.0-only
// dmfb_guest: guest-side dmfb client, no libc (raw BSD syscalls on arm64, private libSystem on x86_64 under FEX).
// Define DMG_NAME (a "prog: " prefix for messages) before including; DMW_HOSTILE keeps a publish timeout silent.
#ifndef DMFB_GUEST_H
#define DMFB_GUEST_H
#include "dmfb.h"
#ifndef DMG_NAME
#define DMG_NAME "dmfb-guest: "
#endif

#if defined(__aarch64__)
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

static inline long dmg_open(const char *p) { return sc6(SYS_open, (long)p, 2 /* O_RDWR */, 0, 0, 0, 0); }
static inline long dmg_mmap(unsigned long n, long fd) { return sc6(SYS_mmap, 0, (long)n, 3, 1 /* MAP_SHARED */, fd, 0); }
static inline void dmg_munmap(void *p, unsigned long n) { sc6(SYS_munmap, (long)p, (long)n, 0, 0, 0, 0); }
static inline void dmg_write(int fd, const char *s, long n) { sc6(SYS_write, fd, (long)s, n, 0, 0, 0); }
static inline void dmg_exit(int code) { sc6(SYS_exit, code, 0, 0, 0, 0, 0); }
static inline void sleep_ms(long ms) {
	long tv[2] = {0, ms * 1000};
	sc6(SYS_select, 0, 0, 0, 0, (long)tv, 0);
}
#elif defined(__x86_64__) /* under FEX, through the private libSystem: only open, mmap, munmap, write, _exit, nanosleep */
extern int dmg_c_open(const char *, int, ...) __asm__("_open");
extern void *dmg_c_mmap(void *, unsigned long, int, int, int, long) __asm__("_mmap");
extern int dmg_c_munmap(void *, unsigned long) __asm__("_munmap");
extern long dmg_c_write(int, const void *, unsigned long) __asm__("_write");
extern void dmg_c_exit(int) __asm__("_exit");
extern int dmg_c_nanosleep(const long *, long *) __asm__("_nanosleep");
static inline long dmg_open(const char *p) { return dmg_c_open(p, 2 /* O_RDWR */); }
static inline long dmg_mmap(unsigned long n, long fd) { return (long)dmg_c_mmap(0, n, 3, 1 /* MAP_SHARED */, (int)fd, 0); }
static inline void dmg_munmap(void *p, unsigned long n) { dmg_c_munmap(p, n); }
static inline void dmg_write(int fd, const char *s, long n) { dmg_c_write(fd, s, (unsigned long)n); }
static inline void dmg_exit(int code) { dmg_c_exit(code); }
static inline void sleep_ms(long ms) {
	long ts[2] = {0, ms * 1000000};
	dmg_c_nanosleep(ts, 0);
}
#else
#error "dmfb_guest.h supports aarch64 and x86_64"
#endif

static inline void say(const char *s) {
	long n = 0;
	while (s[n]) n++;
	dmg_write(2, s, n);
}
static inline void die(const char *s, int code) {
	say(DMG_NAME);
	say(s);
	say("\n");
	dmg_exit(code);
	for (;;) {}
}
static inline int streq(const char *a, const char *b) {
	while (*a && *a == *b) a++, b++;
	return *a == *b;
}

static dmfb_header *H; /* the mapped header, set by dmg_map */

// Release-store the sequence after the pixels and header fields, then wait (bounded) for the ack or a reject.
static __attribute__((noinline)) void publish(uint64_t s) { /* noinline: run.sh inspects this one function */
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

// Non-blocking: 1 and *e filled, 0 when empty. A head more than a ring ahead of the tail is a lying bridge (exit 7).
static __attribute__((noinline, unused)) int dmg_next_event(dmfb_event *e) { /* noinline: g2.sh inspects this function */
	int r = dmfb_ring_pop(H, e);
	if (r < 0) die("event ring head is invalid", 7);
	return r;
}

// Volatile 4-byte stores: FEX raises SIGBUS on an unaligned 8-byte store to a shared mapping, which clang makes
// by merging frame_format and dirty_count (offset 0x4c). Do not let the compiler merge header fields.
static inline void set_frame(uint32_t w, uint32_t h, uint32_t stride, uint32_t ndirty) {
	*(volatile uint32_t *)&H->width = w;
	*(volatile uint32_t *)&H->height = h;
	*(volatile uint32_t *)&H->stride = stride;
	*(volatile uint32_t *)&H->frame_format = DMFB_FORMAT_BGRA8_PREMUL;
	*(volatile uint32_t *)&H->dirty_count = ndirty;
}

static inline void set_frame_scale(uint32_t scale) { *(volatile uint32_t *)&H->frame_scale = scale; }

static inline void dmg_initial_req(uint32_t *w, uint32_t *h, uint32_t *scale) {
	uint32_t rw = *(volatile const uint32_t *)&H->req_width;
	uint32_t rh = *(volatile const uint32_t *)&H->req_height;
	uint32_t rs = *(volatile const uint32_t *)&H->req_scale;
	*w = rw ? rw : *(volatile const uint32_t *)&H->max_width;
	*h = rh ? rh : *(volatile const uint32_t *)&H->max_height;
	*scale = rs ? rs : DMFB_SCALE_1X;
}

// Open the bridge's file and map it. Returns the pixel base; *fd, *W, *Hh are the file and the configured frame size.
static inline uint32_t *dmg_map(const char *path, long *fd, uint32_t *W, uint32_t *Hh) {
	*fd = dmg_open(path);
	if (*fd < 0) die("open failed", 3);
	long m = dmg_mmap(DMFB_HEADER_BYTES, *fd);
	if ((unsigned long)m > (unsigned long)-4096) die("mmap of the header failed", 3);
	dmfb_header *hd = (dmfb_header *)m;
	if (hd->magic != DMFB_MAGIC || hd->version != DMFB_VERSION || hd->format != DMFB_FORMAT_BGRA8_PREMUL)
		die("not a dmfb v1 BGRA8 premultiplied file", 3);
	if (hd->header_bytes != DMFB_HEADER_BYTES || hd->fb_offset != DMFB_HEADER_BYTES) die("unsupported header layout", 3);
	uint64_t map_bytes = hd->map_bytes;
	*W = hd->max_width;
	*Hh = hd->max_height;
	dmg_munmap(hd, DMFB_HEADER_BYTES); /* everything needed is copied; the full mapping replaces this one */
	if (*W < 1 || *Hh < 1 || *W > DMFB_MAX_DIM || *Hh > DMFB_MAX_DIM) die("frame size out of range", 3);
	if (map_bytes < DMFB_HEADER_BYTES + (uint64_t)*W * *Hh * 4) die("mapping smaller than the frame", 3);
	m = dmg_mmap(map_bytes, *fd);
	if ((unsigned long)m > (unsigned long)-4096) die("mmap failed", 3);
	H = (dmfb_header *)m;
	return (uint32_t *)((char *)m + DMFB_HEADER_BYTES);
}

#endif
