/* SPDX-License-Identifier: GPL-3.0-only */
/* The real libdarlinghost table against the marshaller: every function binds on all three guest ABIs to the shape the
 * header's types give it, and six of them are called through hl_i386_call and hl_dispatch with fakes declared from the
 * real header (a wrong signature is a compile error). Guest memory is the first 1 MiB of one mapping for every ABI;
 * ppc contents are big-endian. Build with -I the header's directory, hl_flat.c, hl_abi.c, hl_host.c and
 * gen/libdarlinghost.c, no provider. */
#define HL_TEST 1
#include "../../../../src/startup/mldr/macos/hostlib/hl_flat.h"
#include "../../../../src/startup/mldr/macos/host/ha_cpu.h"
#include <darlinghost.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>

extern const struct emu_hl_library emu_hl_lib_libdarlinghost;
#define LIB (&emu_hl_lib_libdarlinghost)

/* The header's limit and the copy buffer's must agree, or a header change would go unseen. */
_Static_assert(HL_COPY_MAX / sizeof(dh_rect) == DH_MAX_RECTS, "the copy buffer holds exactly DH_MAX_RECTS rects");

static int checks, bad;
#define CHECK(c) do { checks++; if (!(c)) { bad++; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

#define WIN 0x100000u
#define ESP 0x8000u
static uint32_t sp = ESP; /* the guest stack pointer of the next call */
static uint8_t *m;
static struct hl_win win;
static const char *const abi_name[3] = { "i386", "x86_64", "ppc32" };

static void put(int abi, uint32_t g, uint32_t v)
{
	for (int k = 0; k < 4; k++) m[g + (uint32_t)k] = (uint8_t)(v >> (abi == EMU_HL_ABI_PPC32 ? 24 - 8 * k : 8 * k));
}
static uint32_t get(int abi, uint32_t g)
{
	uint32_t v = 0;
	for (int k = 0; k < 4; k++) v |= (uint32_t)m[g + (uint32_t)k] << (abi == EMU_HL_ABI_PPC32 ? 24 - 8 * k : 8 * k);
	return v;
}

/* --- the shapes: i value, O one uint32 out, R<n R>n R<>n a struct of n bytes, Bn<>: a buffer whose length is argument n, A<n
 * the array of 16-byte structs counted by argument n. Arguments are counted from 1. */
static const struct { const char *name, *shape; } want[] = {
	{ "dh_connect", "i i O O O" }, { "dh_disconnect", "i" }, { "dh_doorbell_port", "i i O" }, { "dh_window_create", "i R<40 O" },
	{ "dh_window_set", "i i i R<40 B<6 i" }, { "dh_window_destroy", "i i" }, { "dh_screen_info", "i i R>40" },
	{ "dh_present", "i i R<20 B<5 i A<7 i" }, { "dh_next_event", "i i R>32 i" }, { "dh_readback", "i i B>4 i i O O O" },
	{ "dh_inject_event", "i i R<32" }, { "dh_test_readback", "i R<12 B>4 i i O O O" }, { "dh_test_inject", "i R<12 R<32" },
	{ "dh_audio_open", "i R<>28 O" }, { "dh_audio_write", "i i B<4 i i O" }, { "dh_audio_clock", "i i R>48" },
	{ "dh_audio_read_offscreen", "i i B>4 i O" }, { "dh_audio_close", "i i" }, { "dh_audio_get_device", "i R>20" }, { "dh_vdec_create", "i R<28 B<4 i O" },
	{ "dh_vdec_submit", "i i R<44 B<5 i i" }, { "dh_vdec_next", "i i R>116 i" }, { "dh_vdec_copy_frame", "i i i B>5 i R<28" },
	{ "dh_vdec_release", "i i i" }, { "dh_vdec_flush", "i i i i i" }, { "dh_vdec_destroy", "i i" },
	{ "dh_map", "i i i i O O O" }, { "dh_sync", "i i i i i i" }, { "dh_unmap", "i i i" },
};

static int shape_ok(const struct hl_bound *b, const char *s)
{
	unsigned n = 0;
	for (const char *p = s; *p;) {
		while (*p == ' ') p++;
		if (!*p) break;
		if (n >= b->nargs) return 0;
		const struct hl_param *q = &b->p[n++];
		int ok;
		if (*p == 'i') { ok = q->kind == HL_P_INT_U; p++; }
		else if (*p == 'O') { ok = q->kind == HL_P_ONE && q->acc == HL_ACC_W && q->size == 4; p++; }
		else if (*p == 'B') { ok = q->kind == HL_P_BUF && q->acc == (p[1] == '<' ? HL_ACC_R : HL_ACC_W) && q->len_arg == p[2] - '1'; p += 3; }
		else if (*p == 'A') { ok = q->kind == HL_P_RECS && q->acc == HL_ACC_R && q->len_arg == p[2] - '1' && q->size == 16; p += 3; }
		else { /* R<n, R>n, R<>n */
			int acc = p[1] == '<' && p[2] != '>' ? HL_ACC_R : p[1] == '>' ? HL_ACC_W : HL_ACC_R | HL_ACC_W;
			p += 2 + (p[1] == '<' && p[2] == '>');
			ok = q->kind == HL_P_REC && q->acc == acc && q->size == (unsigned)strtoul(p, (char **)&p, 10);
		}
		if (!ok) return 0;
	}
	return n == b->nargs;
}

static void binds(void)
{
	CHECK(sizeof want / sizeof want[0] == LIB->nfuncs);
	for (size_t k = 0; k < sizeof want / sizeof want[0]; k++)
		for (int abi = 0; abi < 3; abi++) {
			struct hl_bound b;
			char err[160] = "";
			int fi = hl_find(LIB, want[k].name);
			int rc = fi >= 0 ? hl_bind(LIB, (size_t)fi, abi, &b, err, sizeof err) : -1;
			if (rc) printf("cannot bind %s for %s: %s\n", want[k].name, abi_name[abi], err);
			CHECK(rc == 0 && shape_ok(&b, want[k].shape));
			if (rc == 0 && !shape_ok(&b, want[k].shape)) printf("  shape of %s for %s is not %s\n", want[k].name, abi_name[abi], want[k].shape);
		}
	/* dh_test_readback: its struct and its three outs are the four copies the limit allows */
	struct hl_bound b;
	char err[160];
	CHECK(!hl_bind(LIB, (size_t)hl_find(LIB, "dh_test_readback"), EMU_HL_ABI_I386, &b, err, sizeof err) && b.p[1].kind == HL_P_REC && b.p[5].kind == HL_P_ONE);
}

/* --- fakes: each records what the marshaller handed over */
static struct {
	int calls;
	const void *pd, *pixels, *rects, *d, *utf8, *dst, *layout;
	uint32_t v[4], pdv[5], sum, dv[10], lay[7], ad[7];
	uint8_t first;
} seen;

int32_t dh_present(uint32_t conn, uint32_t w, const dh_present_desc *pd, const void *pixels, uint32_t buf_bytes, const dh_rect *rects, uint32_t n)
{
	seen.calls++; seen.pd = pd; seen.pixels = pixels; seen.rects = rects;
	seen.v[0] = conn; seen.v[1] = w; seen.v[2] = buf_bytes; seen.v[3] = n;
	if (pd) memcpy(seen.pdv, pd, sizeof seen.pdv);
	seen.first = pixels ? *(const uint8_t *)pixels : 0;
	seen.sum = 0;
	for (uint32_t i = 0; rects && i < n; i++) seen.sum = seen.sum * 31 + (uint32_t)rects[i].x + 3 * (uint32_t)rects[i].y + 5 * (uint32_t)rects[i].w + 7 * (uint32_t)rects[i].h;
	return rects || !n ? 0 : DH_E_INVAL;
}
int32_t dh_window_set(uint32_t conn, uint32_t w, uint32_t what, const dh_window_desc *d, const void *utf8, uint32_t buf_bytes)
{
	seen.calls++; seen.d = d; seen.utf8 = utf8; seen.v[0] = conn + w; seen.v[1] = what; seen.v[2] = buf_bytes;
	if (d) memcpy(seen.dv, d, sizeof seen.dv);
	seen.first = utf8 ? *(const uint8_t *)utf8 : 0;
	return 0;
}
int32_t dh_vdec_next(uint32_t conn, uint32_t s, dh_vdec_frame *f, uint32_t timeout_us)
{
	(void)conn; (void)s; (void)timeout_us;
	seen.calls++;
	for (unsigned i = 0; i < sizeof *f / 4; i++) ((uint32_t *)f)[i] = 0x1000 + i;
	return 7;
}
int32_t dh_vdec_copy_frame(uint32_t conn, uint32_t s, uint32_t slot, void *dst, uint32_t buf_bytes, const dh_plane_layout *layout)
{
	(void)conn; (void)s;
	seen.calls++; seen.dst = dst; seen.v[0] = slot; seen.v[1] = buf_bytes;
	memcpy(seen.lay, layout, sizeof seen.lay);
	return 0;
}
int32_t dh_audio_open(uint32_t conn, dh_audio_desc *d, uint32_t *ch)
{
	(void)conn;
	seen.calls++;
	memcpy(seen.ad, d, sizeof seen.ad);
	d->latency_us = 555; d->ring_frames = 4096; d->rate_hz = 48000; *ch = 9;
	return 0;
}
int32_t dh_readback(uint32_t conn, uint32_t w, void *out, uint32_t buf_bytes, uint32_t stride, uint32_t *ow, uint32_t *oh, uint32_t *pc)
{
	(void)conn; (void)w; (void)stride;
	seen.calls++; seen.v[0] = buf_bytes;
	*ow = 640; *oh = 480; *pc = 7; *(uint8_t *)out = 0xab;
	return 0;
}

/* Calls name on guest ABI abi with arguments a (up to 8): i386 and x86_64 take 7 and 8 from the stack. */
static int32_t call(int abi, const char *name, void *fn, const uint32_t *a)
{
	struct hl_bound b;
	char err[160];
	int fi = hl_find(LIB, name);
	if (fi < 0 || hl_bind(LIB, (size_t)fi, abi, &b, err, sizeof err)) { bad++; printf("cannot bind %s: %s\n", name, err); return 1; }
	hl_win_reset(); hl_win_set(&win); hl_host_seal();
	if (abi == EMU_HL_ABI_I386) {
		for (unsigned i = 0; i < 8; i++) put(abi, sp + 4 + 4 * i, a[i]);
		return hl_i386_call(&b, fn, sp);
	}
	if (abi == EMU_HL_ABI_X86_64) {
		const uint64_t st[2] = { a[6], a[7] };
		memcpy(m + sp + 8, st, sizeof st); /* sp may be odd */
		struct hl_x64_frame f = { a[0], a[1], a[2], 0xdeadbeefdeadbeefull, a[4], a[5], a[3], 0, sp };
		int32_t rc = hl_dispatch(&b, fn, &f);
		CHECK((uint32_t)rc == (uint32_t)f.rax);
		return rc;
	}
	struct hl_ppc_frame f = { { 0, 0, 0, a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7] } };
	int32_t rc = hl_dispatch(&b, fn, &f);
	CHECK((uint32_t)rc == f.r[3]);
	return rc;
}

#define PD 0x2000u
#define PIX 0x3000u
#define RC 0x4800u
#define WD 0x5000u
#define UT 0x5100u

static void present(int abi)
{
	uint32_t a[8] = { 1, 2, PD, PIX, 64, RC, 0, 0 };
	for (unsigned i = 0; i < 5; i++) put(abi, PD + 4 * i, 100 + i);
	m[PIX] = 0x5a;
	uint32_t want_sum = 0;
	for (uint32_t i = 0; i < 17; i++) {
		put(abi, RC + 16 * i, i + 1); put(abi, RC + 16 * i + 4, 2 * i + 1); put(abi, RC + 16 * i + 8, 3 * i + 1); put(abi, RC + 16 * i + 12, 0x7fff0000u + i);
	}
	for (uint32_t n = 0; n <= 16; n += (n < 2 ? 1 : 14)) { /* 0, 1, 16 */
		want_sum = 0;
		for (uint32_t i = 0; i < n; i++) want_sum = want_sum * 31 + (i + 1) + 3 * (2 * i + 1) + 5 * (3 * i + 1) + 7 * (0x7fff0000u + i);
		a[6] = n; a[5] = n ? RC : 0; seen.calls = 0; seen.rects = (void *)1;
		CHECK(call(abi, "dh_present", (void *)dh_present, a) == 0 && seen.calls == 1 && seen.v[3] == n && seen.sum == want_sum);
		CHECK(n ? seen.rects != m + RC : seen.rects == NULL);
	}
	CHECK(seen.v[0] == 1 && seen.v[1] == 2 && seen.v[2] == 64 && seen.pixels == m + PIX && seen.first == 0x5a);
	CHECK(seen.pdv[0] == 100 && seen.pdv[1] == 101 && seen.pdv[2] == 102 && seen.pdv[3] == 103 && seen.pdv[4] == 104);
	a[5] = RC; a[6] = 17; seen.calls = 0;
	CHECK(call(abi, "dh_present", (void *)dh_present, a) == HL_E_LIMIT && seen.calls == 0);
	a[6] = 0xffffffffu;
	CHECK(call(abi, "dh_present", (void *)dh_present, a) == HL_E_LIMIT && seen.calls == 0);
	/* a NULL array reaches the provider whatever the count: it answers DH_E_INVAL, as the header says */
	a[5] = 0; a[6] = 1;
	CHECK(call(abi, "dh_present", (void *)dh_present, a) == DH_E_INVAL && seen.calls == 1 && seen.rects == NULL);
	a[6] = 17; seen.calls = 0;
	CHECK(call(abi, "dh_present", (void *)dh_present, a) == DH_E_INVAL && seen.calls == 1 && seen.rects == NULL);
	/* 16 rects ending at the window edge, and one byte past it */
	for (unsigned i = 0; i < 64; i++) put(abi, WIN - 256 + 4 * i, i);
	a[5] = WIN - 256; a[6] = 16; seen.calls = 0;
	CHECK(call(abi, "dh_present", (void *)dh_present, a) == 0 && seen.calls == 1);
	a[5] = WIN - 255; seen.calls = 0;
	CHECK(call(abi, "dh_present", (void *)dh_present, a) == HL_E_FAULT && seen.calls == 0);
}

static void window_set(int abi)
{
	uint32_t a[8] = { 3, 4, 0, 0, UT, 6, 0, 0 };
	memcpy(m + UT, "Title", 6);
	for (uint32_t what = 1; what <= 4; what++) { /* TITLE, FRAME, SHOW, HIDE */
		uint32_t d = what == 2 ? WD : 0; /* only FRAME carries a struct: the others pass NULL on */
		for (unsigned i = 0; i < 10; i++) put(abi, WD + 4 * i, 200 + i);
		a[2] = what; a[3] = d; a[4] = what == 1 ? UT : 0; a[5] = what == 1 ? 6 : 0; seen.calls = 0;
		CHECK(call(abi, "dh_window_set", (void *)dh_window_set, a) == 0 && seen.calls == 1);
		CHECK(seen.v[0] == 7 && seen.v[1] == what && seen.v[2] == a[5]);
		CHECK(d ? seen.d != NULL && seen.d != m + WD && seen.dv[0] == 200 && seen.dv[9] == 209 : seen.d == NULL);
		CHECK(what == 1 ? seen.utf8 == m + UT && seen.first == 'T' : seen.utf8 == NULL);
	}
}

static void vdec_next(int abi)
{
	uint32_t a[8] = { 1, 2, 0x6000, 5000, 0, 0, 0, 0 };
	memset(m + 0x6000, 0xee, 128);
	CHECK(call(abi, "dh_vdec_next", (void *)dh_vdec_next, a) == 7);
	int ok = 1;
	for (uint32_t i = 0; i < 29; i++) ok &= get(abi, 0x6000 + 4 * i) == 0x1000 + i; /* 116 bytes, the plane arrays at words 17 to 28 */
	CHECK(ok && m[0x6000 + 116] == 0xee);
}

static void copy_frame(int abi)
{
	uint32_t a[8] = { 1, 2, 3, 0x6300, 4096, 0x6200, 0, 0 };
	static const uint32_t lay[7] = { 3, 0, 1000, 2000, 512, 256, 128 }; /* n_planes, dst_offset[3], bytes_per_row[3] */
	for (unsigned i = 0; i < 7; i++) put(abi, 0x6200 + 4 * i, lay[i]);
	CHECK(call(abi, "dh_vdec_copy_frame", (void *)dh_vdec_copy_frame, a) == 0 && seen.dst == m + 0x6300 && seen.v[0] == 3 && seen.v[1] == 4096);
	CHECK(!memcmp(seen.lay, lay, sizeof lay));
}

static void audio_open(int abi)
{
	uint32_t a[8] = { 1, 0x6400, 0x6500, 0, 0, 0, 0, 0 };
	for (unsigned i = 0; i < 7; i++) put(abi, 0x6400 + 4 * i, 10 + i);
	put(abi, 0x6500, 0);
	CHECK(call(abi, "dh_audio_open", (void *)dh_audio_open, a) == 0 && seen.ad[0] == 10 && seen.ad[6] == 16);
	CHECK(get(abi, 0x6400) == 10 && get(abi, 0x6400 + 12) == 555 && get(abi, 0x6400 + 16) == 4096 && get(abi, 0x6400 + 20) == 48000 && get(abi, 0x6500) == 9);
}

static void readback(int abi)
{
	uint32_t a[8] = { 1, 2, 0x6600, 256, 64, 0x6700, 0x6704, 0x6708 }; /* arguments 7 and 8 come from the stack */
	put(abi, 0x6700, 0); put(abi, 0x6704, 0); put(abi, 0x6708, 0);
	CHECK(call(abi, "dh_readback", (void *)dh_readback, a) == 0 && seen.v[0] == 256 && m[0x6600] == 0xab);
	CHECK(get(abi, 0x6700) == 640 && get(abi, 0x6704) == 480 && get(abi, 0x6708) == 7);
}

/* Arguments 7 and 8 are read from the stack: the last word of the window is fine, one byte further is a fault, and the
 * provider has not run. ppc has no stack arguments. */
static void stack_edge(int abi)
{
	uint32_t a[8] = { 1, 2, 0x6600, 256, 64, 0x6700, 0x6704, 0x6708 };
	uint32_t ok = abi == EMU_HL_ABI_I386 ? WIN - 36 : WIN - 24; /* the return address and 8 or 2 words end at WIN */
	if (abi == EMU_HL_ABI_PPC32) return;
	sp = ok; seen.calls = 0;
	CHECK(call(abi, "dh_readback", (void *)dh_readback, a) == 0 && seen.calls == 1);
	sp = ok + 1; seen.calls = 0;
	CHECK(call(abi, "dh_readback", (void *)dh_readback, a) == HL_E_FAULT && seen.calls == 0);
	sp = ESP;
}

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0); /* a check that failed is seen even if the test crashes after it */
	m = mmap(0, WIN + HA_PAGE_SIZE, PROT_READ | PROT_WRITE, MAP_ANON | MAP_PRIVATE, -1, 0);
	if (m == MAP_FAILED) return 2;
	win = (struct hl_win){ m, WIN, 0 };
	CHECK(!hl_register_engine(EMU_HL_ABI_I386, &hl_abi_i386) && !hl_register_engine(EMU_HL_ABI_X86_64, &hl_abi_x86_64)
		&& !hl_register_engine(EMU_HL_ABI_PPC32, &hl_abi_ppc32));
	binds();
	for (int abi = 0; abi < 3; abi++) {
		present(abi); window_set(abi); vdec_next(abi); copy_frame(abi); audio_open(abi); readback(abi); stack_edge(abi);
	}
	printf("hl_dh_bind_test: %d checks, %d failed\n", checks, bad);
	return bad != 0;
}
