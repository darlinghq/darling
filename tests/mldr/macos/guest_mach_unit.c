/* SPDX-License-Identifier: GPL-3.0-only */
/* Host-only test of guest_mach.{h,c}: fixed byte images for x86_64, i386 and PPC in both directions, then random messages. */
#include "guest_mach.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

#define LE32(v) (uint8_t)(v), (uint8_t)((v) >> 8), (uint8_t)((v) >> 16), (uint8_t)((v) >> 24)
#define BE32(v) (uint8_t)((v) >> 24), (uint8_t)((v) >> 16), (uint8_t)((v) >> 8), (uint8_t)(v)
#define BODY 0xde, 0xad, 0xbe, 0xef, 1, 2, 3, 4

/* ---- fixed images, written by hand from the SDK's mach_msg_*32_t and *64_t layouts ----
 * header bits 0x80001113: complex, remote COPY_SEND (19), local MOVE_SEND (17). Two descriptors: a port (name 0x1103,
 * MOVE_SEND) and a guarded port (context, name 0x2203, flags 3, MOVE_SEND), then 8 body bytes. */
static const uint8_t host64[] = { /* the host layout, and the x86_64 guest's */
	LE32(0x80001113), LE32(64), LE32(0xa03), LE32(0xb03), LE32(0), LE32(0x01020304), LE32(2),
	LE32(0x1103), LE32(0), 0, 0, 0x11, 0,
	0x88, 0x77, 0x66, 0x55, 0x44, 0x33, 0x22, 0x11, 3, 0, 0x11, 4, LE32(0x2203), BODY };
static const uint8_t host32[] = { /* the host layout of a message a 32-bit guest sent: context zero-extended */
	LE32(0x80001113), LE32(64), LE32(0xa03), LE32(0xb03), LE32(0), LE32(0x01020304), LE32(2),
	LE32(0x1103), LE32(0), 0, 0, 0x11, 0,
	0x44, 0x33, 0x22, 0x11, 0, 0, 0, 0, 3, 0, 0x11, 4, LE32(0x2203), BODY };
static const uint8_t i386msg[] = {
	LE32(0x80001113), LE32(60), LE32(0xa03), LE32(0xb03), LE32(0), LE32(0x01020304), LE32(2),
	LE32(0x1103), LE32(0), 0, 0, 0x11, 0,
	0x44, 0x33, 0x22, 0x11, LE32(0x2203), 3, 0, 0x11, 4, BODY };
static const uint8_t ppcmsg[] = {
	BE32(0x80001113), BE32(60), BE32(0xa03), BE32(0xb03), BE32(0), BE32(0x01020304), BE32(2),
	BE32(0x1103), BE32(0), 0, 0, 0x11, 0,
	0x11, 0x22, 0x33, 0x44, BE32(0x2203), 0, 3, 0x11, 4, BODY };

struct abi_case {
	const char *name;
	enum guest_mach_abi abi;
	const uint8_t *guest, *host_of_guest, *host_recv;
	uint32_t gsize, hsize;
	bool be;
};
static const struct abi_case cases[] = {
	{ "x86_64", GM_ABI_X86_64, host64, host64, host64, sizeof host64, sizeof host64, false },
	{ "i386", GM_ABI_I386, i386msg, host32, host32, sizeof i386msg, sizeof host32, false },
	{ "ppc", GM_ABI_PPC, ppcmsg, host32, host32, sizeof ppcmsg, sizeof host32, true },
};

static struct guest_mach mk(enum guest_mach_abi abi)
{
	struct guest_mach gm = { .abi = abi };
	return gm;
}


static void fixed_inline(void)
{
	for (unsigned c = 0; c < 3; c++) {
		const struct abi_case *k = &cases[c];
		struct guest_mach gm = mk(k->abi);
		/* guest to host */
		uint8_t h[256]; uint32_t hs = 0; struct guest_mach_send st;
		kern_return_t kr = guest_mach_send_prepare(&gm, k->guest, k->gsize, h, sizeof h, &hs, &st);
		CHECK(kr == MACH_MSG_SUCCESS && hs == k->hsize && !memcmp(h, k->host_of_guest, k->hsize), "%s to host kr=%#x size %u", k->name, kr, hs);
		/* host to guest */
		uint8_t gb[256]; uint32_t gt = 0;
		kr = guest_mach_recv_convert(&gm, (uint8_t *)memcpy(h, k->host_recv, k->hsize), k->hsize, gb, sizeof gb, &gt);
		CHECK(kr == MACH_MSG_SUCCESS && gt == k->gsize && !memcmp(gb, k->guest, gt), "%s from host kr=%#x total %u", k->name, kr, gt);
	}
}

static void sizes_and_errors(void)
{
	struct guest_mach gm = mk(GM_ABI_I386);
	uint8_t h[256], g[256]; uint32_t n = 0; struct guest_mach_send st;
	CHECK(guest_mach_send_prepare(&gm, i386msg, 20, h, sizeof h, &n, &st) == MACH_SEND_MSG_TOO_SMALL, "short header");
	CHECK(guest_mach_send_prepare(&gm, i386msg, 58, h, sizeof h, &n, &st) == MACH_SEND_MSG_TOO_SMALL, "unaligned size");
	CHECK(guest_mach_send_prepare(&gm, i386msg, 40, h, sizeof h, &n, &st) == MACH_SEND_MSG_TOO_SMALL, "descriptor cut off");
	CHECK(guest_mach_send_prepare(&gm, i386msg, sizeof i386msg, h, 62, &n, &st) == MACH_SEND_TOO_LARGE, "host buffer too small");
	memcpy(g, i386msg, sizeof i386msg); g[28 + 11] = 7;
	CHECK(guest_mach_send_prepare(&gm, g, sizeof i386msg, h, sizeof h, &n, &st) == MACH_SEND_INVALID_TYPE, "unknown descriptor type");
	memcpy(g, i386msg, sizeof i386msg); g[24] = 0xff;
	CHECK(guest_mach_send_prepare(&gm, g, sizeof i386msg, h, sizeof h, &n, &st) == MACH_SEND_TOO_LARGE, "descriptor count");
	memcpy(h, host32, sizeof host32);
	uint32_t gt = 0;
	CHECK(guest_mach_recv_convert(&gm, h, sizeof host32, g, 50, &gt) == MACH_RCV_TOO_LARGE && gt == 60, "guest buffer too small: %u", gt);
	CHECK(guest_mach_recv_convert(&gm, h, 40, g, sizeof g, &gt) == MACH_RCV_INVALID_DATA, "host size beyond the data");
}

/* ---- random messages: a model, written out independently as a guest image and as a host image ---- */
static uint64_t rng = 0x9e3779b97f4a7c15ull;
static uint32_t rnd(void) { rng ^= rng << 13; rng ^= rng >> 7; rng ^= rng << 17; return (uint32_t)(rng >> 16); }

struct model { uint32_t bits, rp, lp, vp, id; int nd, blen; struct { int guarded; uint32_t name, disp, flags; uint64_t ctx; } d[8]; uint8_t body[64]; };

static void put_n(uint8_t *p, uint64_t v, int width, bool be) { for (int i = 0; i < width; i++) p[be ? width - 1 - i : i] = (uint8_t)(v >> (8 * i)); }

/* size of the image; wide = 64-bit descriptors */
static uint32_t render(const struct model *m, uint8_t *o, bool wide, bool be)
{
	uint32_t hdr[6] = { m->bits, 0, m->rp, m->lp, m->vp, m->id };
	for (int i = 0; i < 6; i++) put_n(o + 4 * i, hdr[i], 4, be);
	uint32_t at = 24;
	if (m->bits & MACH_MSGH_BITS_COMPLEX) {
		put_n(o + at, (uint64_t)m->nd, 4, be); at += 4;
		for (int i = 0; i < m->nd; i++) {
			uint8_t *p = o + at; memset(p, 0, 16);
			if (!m->d[i].guarded) { put_n(p, m->d[i].name, 4, be); p[10] = (uint8_t)m->d[i].disp; p[11] = 0; at += 12; continue; }
			if (wide) { put_n(p, m->d[i].ctx, 8, be); put_n(p + 8, m->d[i].flags, 2, be); p[10] = (uint8_t)m->d[i].disp; p[11] = 4; put_n(p + 12, m->d[i].name, 4, be); at += 16; }
			else { put_n(p, m->d[i].ctx, 4, be); put_n(p + 4, m->d[i].name, 4, be); put_n(p + 8, m->d[i].flags, 2, be); p[10] = (uint8_t)m->d[i].disp; p[11] = 4; at += 12; }
		}
	}
	memcpy(o + at, m->body, (size_t)m->blen);
	at += (uint32_t)m->blen;
	put_n(o + 4, at, 4, be);
	return at;
}

static void random_inline(void)
{
	for (int iter = 0; iter < 3000; iter++) {
		const struct abi_case *k = &cases[iter % 3];
		struct guest_mach gm = mk(k->abi);
		bool wide = k->abi == GM_ABI_X86_64;
		struct model m = { .bits = (rnd() & 0x1f1f) | ((rnd() & 1) ? MACH_MSGH_BITS_COMPLEX : 0), .rp = rnd(), .lp = rnd(), .vp = rnd(), .id = rnd(), .blen = (int)(rnd() % 16) * 4 };
		m.nd = m.bits & MACH_MSGH_BITS_COMPLEX ? (int)(rnd() % 9) : 0;
		for (int i = 0; i < m.nd; i++) m.d[i] = (typeof(m.d[0])){ rnd() & 1, rnd(), rnd() & 0xff, rnd() & 0xffff, wide ? ((uint64_t)rnd() << 32 | rnd()) : rnd() };
		for (int i = 0; i < m.blen; i++) m.body[i] = (uint8_t)rnd();
		uint8_t g[1024], want[1024], h[1024], back[1024];
		uint32_t gs = render(&m, g, wide, k->be), hs = 0, ws = render(&m, want, true, false);
		struct guest_mach_send st;
		kern_return_t kr = guest_mach_send_prepare(&gm, g, gs, h, sizeof h, &hs, &st);
		CHECK(kr == MACH_MSG_SUCCESS && hs == ws && !memcmp(h, want, ws), "random %d %s to host", iter, k->name);
		uint32_t gt = 0;
		kr = guest_mach_recv_convert(&gm, h, hs, back, sizeof back, &gt);
		CHECK(kr == MACH_MSG_SUCCESS && gt == gs && !memcmp(back, g, gs), "random %d %s from host", iter, k->name);
	}
}

int main(void)
{
	fixed_inline();
	sizes_and_errors();
	random_inline();
	printf("%s: %d checks, %d failed\n", fails ? "FAIL" : "ok", checks, fails);
	return fails ? 1 : 0;
}
