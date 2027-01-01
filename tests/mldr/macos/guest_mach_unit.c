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

/* the AV trailer (type 7): the host's is 68 bytes with an 8-byte context, a 32-bit guest's is 64 with a 4-byte one */
#define AUDIT(F) F(1), F(2), F(3), F(4), F(5), F(6), F(7), F(8)
#define L(v) LE32(v)
#define B(v) BE32(v)
static const uint8_t trl_host[] = { L(0), L(68), L(5), L(0x1f5), L(0x14), AUDIT(L),
	0x88, 0x77, 0x66, 0x55, 0x44, 0x33, 0x22, 0x11, L(0x0a0b0c0d), L(0x0e0f1011) };
static const uint8_t trl_i386[] = { L(0), L(64), L(5), L(0x1f5), L(0x14), AUDIT(L), 0x88, 0x77, 0x66, 0x55, L(0x0a0b0c0d), L(0x0e0f1011) };
static const uint8_t trl_ppc[] = { B(0), B(64), B(5), B(0x1f5), B(0x14), AUDIT(B), 0x55, 0x66, 0x77, 0x88, B(0x0a0b0c0d), B(0x0e0f1011) };

struct abi_case {
	const char *name;
	enum guest_mach_abi abi;
	const uint8_t *guest, *host_of_guest, *host_recv, *trl;
	uint32_t gsize, hsize, trlsize;
	bool be;
};
static const struct abi_case cases[] = {
	{ "x86_64", GM_ABI_X86_64, host64, host64, host64, trl_host, sizeof host64, sizeof host64, sizeof trl_host, false },
	{ "i386", GM_ABI_I386, i386msg, host32, host32, trl_i386, sizeof i386msg, sizeof host32, sizeof trl_i386, false },
	{ "ppc", GM_ABI_PPC, ppcmsg, host32, host32, trl_ppc, sizeof ppcmsg, sizeof host32, sizeof trl_ppc, true },
};

static struct guest_mach mk(enum guest_mach_abi abi)
{
	struct guest_mach gm = { .abi = abi };
	return gm;
}

static void put32(uint8_t *p, uint32_t v, bool be) { for (int i = 0; i < 4; i++) p[be ? 3 - i : i] = (uint8_t)(v >> (8 * i)); }
static uint32_t get32(const uint8_t *p, bool be) { uint32_t v = 0; for (int i = 0; i < 4; i++) v |= (uint32_t)p[be ? 3 - i : i] << (8 * i); return v; }

static void fixed_inline(void)
{
	for (unsigned c = 0; c < 3; c++) {
		const struct abi_case *k = &cases[c];
		struct guest_mach gm = mk(k->abi);
		/* guest to host */
		uint8_t h[256]; uint32_t hs = 0; struct guest_mach_send st;
		kern_return_t kr = guest_mach_send_prepare(&gm, k->guest, k->gsize, h, sizeof h, &hs, &st);
		CHECK(kr == MACH_MSG_SUCCESS && hs == k->hsize && !memcmp(h, k->host_of_guest, k->hsize), "%s to host kr=%#x size %u", k->name, kr, hs);
		/* host to guest, every trailer size the kernel produces */
		static const uint32_t tsz[] = { 8, 12, 20, 52, 60, 68 };
		for (unsigned t = 0; t < 6; t++) {
			uint8_t hb[256], gb[256], want[256];
			memcpy(hb, k->host_recv, k->hsize);
			memcpy(hb + k->hsize, trl_host, tsz[t]);
			put32(hb + k->hsize + 4, tsz[t], false);
			uint32_t gt = 0;
			kr = guest_mach_recv_convert(&gm, hb, k->hsize + tsz[t], gb, sizeof gb, &gt);
			/* the expected trailer: the 68-byte image cut where the kernel cuts, context narrowed for 32 bits */
			uint32_t wt = k->abi == GM_ABI_X86_64 || tsz[t] < 60 ? tsz[t] : tsz[t] - 4;
			memcpy(want, k->guest, k->gsize);
			memcpy(want + k->gsize, k->trl, wt);
			put32(want + k->gsize + 4, wt, k->be);
			CHECK(kr == MACH_MSG_SUCCESS && gt == k->gsize + wt && !memcmp(gb, want, gt), "%s from host trailer %u kr=%#x total %u", k->name, tsz[t], kr, gt);
		}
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
	memcpy(h, host32, sizeof host32); memcpy(h + sizeof host32, trl_host, 68); put32(h + sizeof host32 + 4, 68, false);
	uint32_t gt = 0;
	CHECK(guest_mach_recv_convert(&gm, h, sizeof host32 + 68, g, 100, &gt) == MACH_RCV_TOO_LARGE && gt == 60 + 64, "guest buffer too small: %u", gt);
	put32(h + sizeof host32 + 4, 40, false);
	CHECK(guest_mach_recv_convert(&gm, h, sizeof host32 + 68, g, sizeof g, &gt) == MACH_RCV_INVALID_DATA, "trailer size the kernel never sends");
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
	static const uint32_t tsz[] = { 8, 12, 20, 52, 60, 68 };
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
		uint32_t tz = tsz[rnd() % 6], wt = wide || tz < 60 ? tz : tz - 4, gt = 0;
		memcpy(h + hs, trl_host, tz); put32(h + hs + 4, tz, false);
		for (uint32_t i = 8; i < tz; i++) h[hs + i] = (uint8_t)rnd();
		uint8_t hcopy[1200]; memcpy(hcopy, h, hs + tz);
		kr = guest_mach_recv_convert(&gm, h, hs + tz, back, sizeof back, &gt);
		CHECK(kr == MACH_MSG_SUCCESS && gt == gs + wt && !memcmp(back, g, gs), "random %d %s from host message", iter, k->name);
		/* trailer word by word: words up to the audit token are byte-swapped, the context keeps its low 32 bits */
		const uint8_t *ht = hcopy + hs, *gtp = back + gs;
		bool ok = get32(gtp + 4, k->be) == wt && get32(gtp, k->be) == get32(ht, false);
		for (uint32_t o = 8; o < (tz < 52 ? tz : 52); o += 4) ok &= get32(gtp + o, k->be) == get32(ht + o, false);
		if (tz >= 60) ok &= wide ? !memcmp(gtp + 52, ht + 52, tz - 52) : get32(gtp + 52, k->be) == get32(ht + 52, false);
		if (tz == 68 && !wide) ok &= get32(gtp + 56, k->be) == get32(ht + 60, false) && get32(gtp + 60, k->be) == get32(ht + 64, false);
		CHECK(ok, "random %d %s trailer %u", iter, k->name, tz);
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
