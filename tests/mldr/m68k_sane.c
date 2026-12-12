// Copyright (C) 2026 Darling contributors
//
// Host-side test of engine-native SANE Pack4 (_FP68K, 0xA9EB) arithmetic and comparisons
// (plan task T6a). Vectors are from Apple Numerics Manual (2nd ed., 1988) and IEEE 754-1985.
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>
#include "emu_m68k.h"
#include "emu_m68k_test.h"

#define GUEST_SIZE 0x200000u
static const uint32_t bases[] = { 0x00C00000u, 0x00A00000u, 0x00800000u, 0x00D00000u };
static uint32_t base;
#define LOWMEM (base)
#define REGS (base + 0x10000u)
#define STUBS (base + 0x11000u)
#define NSTUBS 16u
#define CODE (base + 0x20000u)
#define DATA (base + 0x40000u)
#define STACK (base + 0x80000u)
#define STUB(n) (STUBS + 2u * (n))
#define SANE_STUB 4u
#define SANE_ENV 0x0A4Au

#define HI(a) ((uint16_t)((a) >> 16))
#define LO(a) ((uint16_t)(a))

// Pack4 format bits and opcodes (Apple Numerics Manual, Multiversal SANE.yaml).
#define FX 0x0000u
#define FD 0x0800u
#define FS 0x1000u
#define FI 0x2000u
#define FL 0x2800u
#define FC 0x3000u

#define OP_ADD 0x00u
#define OP_SUB 0x02u
#define OP_MUL 0x04u
#define OP_DIV 0x06u
#define OP_CMP 0x08u
#define OP_CPX 0x0Au
#define OP_REM 0x0Cu
#define OP_NEG 0x0Du
#define OP_ABS 0x0Fu
#define OP_CPYSGN 0x11u
#define OP_SQRT 0x12u
#define OP_NEXT 0x13u
#define OP_RINT 0x14u
#define OP_TINT 0x16u
#define OP_SCALB 0x18u
#define OP_LOGB 0x1Au

// the exception flags of the environment word (Apple Numerics Manual, Table 22-1)
#define EXC_INV  0x0100u
#define EXC_UNFL 0x0200u
#define EXC_OVFL 0x0400u
#define EXC_DIV0 0x0800u
#define EXC_INEX 0x1000u

#define RND_NEAR 0x0000u
#define RND_UP   0x2000u
#define RND_DOWN 0x4000u
#define RND_ZERO 0x6000u
#define PRE_EXT  0x0000u
#define PRE_DBL  0x0020u
#define PRE_SGL  0x0040u
#define PRE_RESV 0x0060u

typedef struct { uint16_t se; uint64_t man; } x80;

static int failures;
static void check(int ok, const char* what)
{
	if (!ok)
	{
		printf("FAIL: %s\n", what);
		failures++;
	}
}

static uint16_t rd16(uint32_t a)
{
	const uint8_t* p = a < M68K_LOWMEM_SIZE ? (const uint8_t*)(uintptr_t)(LOWMEM + a) : (const uint8_t*)(uintptr_t)a;
	uint16_t v;
	memcpy(&v, p, 2);
	return __builtin_bswap16(v);
}

static uint32_t rd32(uint32_t a)
{
	const uint8_t* p = a < M68K_LOWMEM_SIZE ? (const uint8_t*)(uintptr_t)(LOWMEM + a) : (const uint8_t*)(uintptr_t)a;
	uint32_t v;
	memcpy(&v, p, 4);
	return __builtin_bswap32(v);
}

static uint64_t rd64(uint32_t a) { return ((uint64_t)rd32(a) << 32) | rd32(a + 4); }

static void wr16(uint32_t a, uint16_t v)
{
	uint8_t* p = a < M68K_LOWMEM_SIZE ? (uint8_t*)(uintptr_t)(LOWMEM + a) : (uint8_t*)(uintptr_t)a;
	v = __builtin_bswap16(v);
	memcpy(p, &v, 2);
}

static void wr32(uint32_t a, uint32_t v)
{
	uint8_t* p = a < M68K_LOWMEM_SIZE ? (uint8_t*)(uintptr_t)(LOWMEM + a) : (uint8_t*)(uintptr_t)a;
	v = __builtin_bswap32(v);
	memcpy(p, &v, 4);
}

static void wr64(uint32_t a, uint64_t v) { wr32(a, (uint32_t)(v >> 32)); wr32(a + 4, (uint32_t)v); }

static x80 rd_x80(uint32_t a) { return (x80){ rd16(a), rd64(a + 2) }; }
static void wr_x80(uint32_t a, x80 v) { wr16(a, v.se); wr64(a + 2, v.man); }
static int eq_x80(x80 a, x80 b) { return a.se == b.se && a.man == b.man; }

static void put_words(uint32_t at, const uint16_t* w, size_t n)
{
	for (size_t i = 0; i < n; i++)
		wr16(at + 2u * (uint32_t)i, w[i]);
}
#define PUT(at, ...) do { const uint16_t w_[] = { __VA_ARGS__ }; put_words(at, w_, sizeof(w_) / 2); } while (0)

static void init_regs(uint32_t sp)
{
	memset((void*)(uintptr_t)REGS, 0, sizeof(struct m68k_regs));
	wr32(REGS + 32 + 4 * 7, sp);
	wr32(REGS + 64, CODE);
	wr16(REGS + 68, 0x2000);
	wr32(REGS + 76, sp);
}

static uint32_t run_bin(m68k_ctx* ctx, uint16_t env, uint16_t op, uint32_t dst, uint32_t src, uint16_t* out_sr, uint32_t* out_d0)
{
	wr16(SANE_ENV, env);
	PUT(CODE,
		0x4879, HI(src), LO(src),                 // PEA (src).L
		0x4879, HI(dst), LO(dst),                 // PEA (dst).L
		0x3F3C, op,                               // MOVE.W #op,-(SP)
		0x4EB9, HI(STUB(SANE_STUB)), LO(STUB(SANE_STUB)), // JSR stub 4
		0x40F9, HI(DATA + 0x100), LO(DATA + 0x100),       // MOVE.W SR,(DATA+0x100).L
		0x4EF9, HI(STUB(0)), LO(STUB(0)));        // JMP stub 0
	init_regs(STACK);
	wr32(REGS, 0x12340000u);
	const uint32_t ev = m68k_run(ctx, REGS, 0);
	if (out_sr)
		*out_sr = rd16(DATA + 0x100);
	if (out_d0)
		*out_d0 = rd32(REGS);
	return ev;
}

static uint32_t run_un(m68k_ctx* ctx, uint16_t env, uint16_t op, uint32_t dst)
{
	wr16(SANE_ENV, env);
	PUT(CODE,
		0x4879, HI(dst), LO(dst),
		0x3F3C, op,
		0x4EB9, HI(STUB(SANE_STUB)), LO(STUB(SANE_STUB)),
		0x4EF9, HI(STUB(0)), LO(STUB(0)));
	init_regs(STACK);
	return m68k_run(ctx, REGS, 0);
}

#define DST_A (DATA)
#define SRC_A (DATA + 16u)

static const x80 X_P0      = { 0x0000u, 0x0000000000000000ULL };
static const x80 X_M0      = { 0x8000u, 0x0000000000000000ULL };
static const x80 X_ONE     = { 0x3FFFu, 0x8000000000000000ULL };
static const x80 X_MONE    = { 0xBFFFu, 0x8000000000000000ULL };
static const x80 X_HALF    = { 0x3FFEu, 0x8000000000000000ULL };
static const x80 X_TWO     = { 0x4000u, 0x8000000000000000ULL };
static const x80 X_THREE   = { 0x4000u, 0xC000000000000000ULL };
static const x80 X_FIVE    = { 0x4001u, 0xA000000000000000ULL };
static const x80 X_PINF    = { 0x7FFFu, 0x0000000000000000ULL };
static const x80 X_MINF    = { 0xFFFFu, 0x0000000000000000ULL };
static const x80 X_QNAN    = { 0x7FFFu, 0x4042000000000000ULL };
static const x80 X_SNAN    = { 0x7FFFu, 0x0011000000000000ULL };
static const x80 X_MINNORM = { 0x0001u, 0x8000000000000000ULL };
static const x80 X_E0NORM  = { 0x0000u, 0x8000000000000000ULL };
static const x80 X_MAXDEN  = { 0x0000u, 0x7FFFFFFFFFFFFFFFULL };
static const x80 X_MINDEN  = { 0x0000u, 0x0000000000000001ULL };
static const x80 X_MAXFIN  = { 0x7FFEu, 0xFFFFFFFFFFFFFFFFULL };

static uint32_t op_bin(m68k_ctx* ctx, uint16_t env, uint16_t op, x80 dst, x80 src, x80* out, uint16_t* sr, uint32_t* d0)
{
	wr_x80(DST_A, dst);
	wr_x80(SRC_A, src);
	const uint32_t ev = run_bin(ctx, env, op, DST_A, SRC_A, sr, d0);
	if (out)
		*out = rd_x80(DST_A);
	return ev;
}

static uint32_t op_un(m68k_ctx* ctx, uint16_t env, uint16_t op, x80 dst, x80* out)
{
	wr_x80(DST_A, dst);
	const uint32_t ev = run_un(ctx, env, op, DST_A);
	if (out)
		*out = rd_x80(DST_A);
	return ev;
}

static void test_arith_and_formats(m68k_ctx* ctx)
{
	x80 r;
	check(op_bin(ctx, 0, FX | OP_ADD, X_TWO, X_THREE, &r, NULL, NULL) == M68K_EVENT(M68K_EVENT_RETURN, 0)
		&& eq_x80(r, X_FIVE) && rd16(SANE_ENV) == 0, "2 + 3 == 5 exact");
	check(rd32(REGS + 32 + 4 * 7) == STACK, "binary Pack4 pops 10 bytes of args plus return address");
	check(op_bin(ctx, 0, FX | OP_SUB, X_FIVE, X_THREE, &r, NULL, NULL) == M68K_EVENT(M68K_EVENT_RETURN, 0)
		&& eq_x80(r, X_TWO), "5 - 3 == 2");
	check(op_bin(ctx, 0, FX | OP_MUL, X_TWO, X_HALF, &r, NULL, NULL) == M68K_EVENT(M68K_EVENT_RETURN, 0)
		&& eq_x80(r, X_ONE), "2 * 0.5 == 1");
	check(op_bin(ctx, 0, FX | OP_DIV, X_ONE, X_THREE, &r, NULL, NULL) == M68K_EVENT(M68K_EVENT_RETURN, 0)
		&& r.se == 0x3FFDu && r.man == 0xAAAAAAAAAAAAAAABULL && rd16(SANE_ENV) == EXC_INEX, "1 / 3 rounds to even, sets INEX");

	// All source formats: FD (double 2.5), FS (single -1.5), FI (int16 -7), FL (int32 100000), FC (comp & comp NaN)
	wr_x80(DST_A, X_ONE);
	wr64(SRC_A, 0x4004000000000000ULL);
	run_bin(ctx, 0, FD | OP_ADD, DST_A, SRC_A, NULL, NULL);
	check(eq_x80(rd_x80(DST_A), (x80){ 0x4000u, 0xE000000000000000ULL }), "FD 1 + 2.5 == 3.5");

	wr_x80(DST_A, X_TWO);
	wr32(SRC_A, 0xBFC00000u);
	run_bin(ctx, 0, FS | OP_MUL, DST_A, SRC_A, NULL, NULL);
	check(eq_x80(rd_x80(DST_A), (x80){ 0xC000u, 0xC000000000000000ULL }), "FS 2 * -1.5 == -3");

	wr_x80(DST_A, X_FIVE);
	wr16(SRC_A, (uint16_t)-7);
	run_bin(ctx, 0, FI | OP_ADD, DST_A, SRC_A, NULL, NULL);
	check(eq_x80(rd_x80(DST_A), (x80){ 0xC000u, 0x8000000000000000ULL }), "FI 5 + (-7) == -2");

	wr_x80(DST_A, X_ONE);
	wr32(SRC_A, 100000u);
	run_bin(ctx, 0, FL | OP_ADD, DST_A, SRC_A, NULL, NULL);
	check(eq_x80(rd_x80(DST_A), (x80){ 0x400Fu, 0xC350800000000000ULL }), "FL 1 + 100000 == 100001");

	wr_x80(DST_A, X_ONE);
	wr64(SRC_A, 0x8000000000000000ULL); // comp NaN (NANCOMP = 20)
	run_bin(ctx, 0, FC | OP_ADD, DST_A, SRC_A, NULL, NULL);
	r = rd_x80(DST_A);
	check((r.se & 0x7FFFu) == 0x7FFFu && (r.man & (1ULL << 62)) != 0 && ((r.man >> 48) & 0xFFu) == 20u
		&& rd16(SANE_ENV) == 0, "FC comp NaN propagates as QNaN(20) with no invalid");

	// Signed zeros, infinities, NaNs (Table 5-1 codes)
	op_bin(ctx, 0, FX | OP_ADD, X_P0, X_M0, &r, NULL, NULL);
	check(eq_x80(r, X_P0), "(+0) + (-0) == +0 in nearest");
	op_bin(ctx, RND_DOWN, FX | OP_ADD, X_P0, X_M0, &r, NULL, NULL);
	check(eq_x80(r, X_M0), "(+0) + (-0) == -0 in downward");
	op_bin(ctx, 0, FX | OP_DIV, X_ONE, X_M0, &r, NULL, NULL);
	check(eq_x80(r, X_MINF) && rd16(SANE_ENV) == EXC_DIV0, "1 / -0 == -Inf + DIV0");
	op_bin(ctx, 0, FX | OP_DIV, X_P0, X_M0, &r, NULL, NULL);
	check(r.se == 0x7FFFu && r.man == 0x4004000000000000ULL && rd16(SANE_ENV) == EXC_INV, "0 / -0 == NAN(4) + INV");
	op_bin(ctx, 0, FX | OP_ADD, X_PINF, X_MINF, &r, NULL, NULL);
	check(r.se == 0x7FFFu && r.man == 0x4002000000000000ULL && rd16(SANE_ENV) == EXC_INV, "+Inf + -Inf == NAN(2) + INV");
	op_bin(ctx, 0, FX | OP_MUL, X_P0, X_PINF, &r, NULL, NULL);
	check(r.se == 0x7FFFu && r.man == 0x4008000000000000ULL && rd16(SANE_ENV) == EXC_INV, "0 * Inf == NAN(8) + INV");
	op_bin(ctx, 0, FX | OP_ADD, X_QNAN, X_ONE, &r, NULL, NULL);
	check((r.se & 0x7FFFu) == 0x7FFFu && (r.man & (1ULL << 62)) != 0 && rd16(SANE_ENV) == 0, "QNaN + 1 raises no invalid");
	op_bin(ctx, 0, FX | OP_ADD, X_SNAN, X_ONE, &r, NULL, NULL);
	check((r.se & 0x7FFFu) == 0x7FFFu && (r.man & (1ULL << 62)) != 0 && rd16(SANE_ENV) == EXC_INV, "SNaN + 1 quietizes and raises INV");

	// Denormals & explicit integer bit (Table 2-7)
	op_bin(ctx, 0, FX | OP_ADD, X_MINDEN, X_MINDEN, &r, NULL, NULL);
	check(eq_x80(r, (x80){ 0x0000u, 2ULL }) && rd16(SANE_ENV) == 0, "denorm + denorm exact: no UNFL/INEX");
	op_bin(ctx, 0, FX | OP_DIV, X_E0NORM, X_TWO, &r, NULL, NULL);
	check(eq_x80(r, (x80){ 0x0000u, 0x4000000000000000ULL }) && rd16(SANE_ENV) == 0, "2^-16383 / 2 exact denorm: no UNFL");
	op_bin(ctx, 0, FX | OP_DIV, (x80){ 0x0000u, 0x8000000000000001ULL }, X_TWO, &r, NULL, NULL);
	check(eq_x80(r, (x80){ 0x0000u, 0x4000000000000000ULL }) && rd16(SANE_ENV) == (EXC_UNFL | EXC_INEX),
		"tiny + inexact sets UNFL | INEX");
	op_bin(ctx, 0, FX | OP_ADD, (x80){ 0x4000u, 0x4000000000000000ULL }, X_ONE, &r, NULL, NULL);
	check(eq_x80(r, X_TWO), "unnormal (e=0x4000, I=0, f=0.5) + 1 == 2");
	wr_x80(DST_A, X_P0);
	wr64(SRC_A, 0x0000000000000001ULL); // double smallest subnormal = 2^-1074
	run_bin(ctx, 0, FD | OP_ADD, DST_A, SRC_A, NULL, NULL);
	check(eq_x80(rd_x80(DST_A), (x80){ 0x3BCDu, 0x8000000000000000ULL }) && rd16(SANE_ENV) == 0,
		"FD subnormal 2^-1074 converts exactly to extended");
	wr_x80(DST_A, X_P0);
	wr32(SRC_A, 0x00000001u); // single smallest subnormal = 2^-149
	run_bin(ctx, 0, FS | OP_ADD, DST_A, SRC_A, NULL, NULL);
	check(eq_x80(rd_x80(DST_A), (x80){ 0x3F6Au, 0x8000000000000000ULL }) && rd16(SANE_ENV) == 0,
		"FS subnormal 2^-149 converts exactly to extended");

	// Rounding modes & precisions
	op_bin(ctx, RND_UP, FX | OP_DIV, X_ONE, X_THREE, &r, NULL, NULL);
	check(r.man == 0xAAAAAAAAAAAAAAABULL, "1/3 upward rounds up");
	op_bin(ctx, RND_DOWN, FX | OP_DIV, X_ONE, X_THREE, &r, NULL, NULL);
	check(r.man == 0xAAAAAAAAAAAAAAULL * 0x100ULL + 0xAAULL, "1/3 downward rounds down");
	op_bin(ctx, PRE_SGL, FX | OP_ADD, X_ONE, (x80){ 0x3FE7u, 0x8000000000000000ULL }, &r, NULL, NULL); // 1 + 2^-24
	check(eq_x80(r, X_ONE) && rd16(SANE_ENV) == (PRE_SGL | EXC_INEX), "single rounding precision rounds 1+2^-24 to 1");
	op_bin(ctx, PRE_DBL, FX | OP_ADD, X_ONE, (x80){ 0x3FE7u, 0x8000000000000000ULL }, &r, NULL, NULL);
	check(!eq_x80(r, X_ONE) && rd16(SANE_ENV) == PRE_DBL, "double rounding precision keeps 1+2^-24 exact");
}

static void test_cmp_rem_unary_aux(m68k_ctx* ctx)
{
	x80 r;
	uint16_t sr = 0;
	uint32_t d0 = 0;

	// Table 20-1 comparisons
	op_bin(ctx, 0, FX | OP_CMP, X_FIVE, X_TWO, NULL, &sr, NULL);
	check((sr & 0x1Fu) == 0x00u, "FCMP 5 > 2 -> CCR 0x00");
	op_bin(ctx, 0, FX | OP_CMP, X_TWO, X_FIVE, NULL, &sr, NULL);
	check((sr & 0x1Fu) == 0x19u, "FCMP 2 < 5 -> CCR 0x19 (X,N,C)");
	op_bin(ctx, 0, FX | OP_CMP, X_P0, X_M0, NULL, &sr, NULL);
	check((sr & 0x1Fu) == 0x04u, "FCMP +0 == -0 -> CCR 0x04 (Z)");
	op_bin(ctx, 0, FX | OP_CMP, X_QNAN, X_ONE, NULL, &sr, NULL);
	check((sr & 0x1Fu) == 0x02u && rd16(SANE_ENV) == 0, "FCMP QNaN -> CCR 0x02 (V), no INV");
	op_bin(ctx, 0, FX | OP_CPX, X_QNAN, X_ONE, NULL, &sr, NULL);
	check((sr & 0x1Fu) == 0x02u && rd16(SANE_ENV) == EXC_INV, "FCPX QNaN -> CCR 0x02 (V) + INV");
	op_bin(ctx, 0, FX | OP_CMP, X_SNAN, X_ONE, NULL, &sr, NULL);
	check((sr & 0x1Fu) == 0x02u && rd16(SANE_ENV) == EXC_INV, "FCMP SNaN -> CCR 0x02 (V) + INV");

	// FREM (Apple Numerics Manual examples & D0.W 7-bit signed quotient)
	op_bin(ctx, 0, FX | OP_REM, X_FIVE, X_THREE, &r, NULL, &d0);
	check(eq_x80(r, X_MONE) && (int16_t)(d0 & 0xFFFFu) == 2 && (d0 >> 16) == 0x1234u && rd16(SANE_ENV) == 0,
		"5 rem 3 == -1, D0.W == 2, D0 high word kept");
	op_bin(ctx, 0, FX | OP_REM, X_THREE, X_TWO, &r, NULL, &d0);
	check(eq_x80(r, X_MONE) && (int16_t)(d0 & 0xFFFFu) == 2, "3 rem 2 == -1 (tie to even n=2)");
	op_bin(ctx, 0, FX | OP_REM, X_ONE, X_TWO, &r, NULL, &d0);
	check(eq_x80(r, X_ONE) && (int16_t)(d0 & 0xFFFFu) == 0, "1 rem 2 == 1 (tie to even n=0)");
	op_bin(ctx, 0, FX | OP_REM, (x80){ 0xC001u, 0xA000000000000000ULL }, X_THREE, &r, NULL, &d0); // -5 rem 3
	check(eq_x80(r, X_ONE) && (int16_t)(d0 & 0xFFFFu) == -2, "-5 rem 3 == +1, D0.W == -2");
	op_bin(ctx, 0, FX | OP_REM, (x80){ 0xC001u, 0xC000000000000000ULL }, X_THREE, &r, NULL, &d0); // -6 rem 3
	check(eq_x80(r, X_M0) && (int16_t)(d0 & 0xFFFFu) == -2, "-6 rem 3 == -0, D0.W == -2");
	op_bin(ctx, 0, FX | OP_REM, (x80){ 0x4008u, 0xFA00000000000000ULL }, X_THREE, &r, NULL, &d0); // 1000 rem 3
	check(eq_x80(r, X_ONE) && (int16_t)(d0 & 0xFFFFu) == 77, "1000 rem 3 == 1, D0.W == 77 (333 & 0x7F)");
	op_bin(ctx, 0, FX | OP_REM, (x80){ 0x7E7Fu, 0x8000000000000000ULL }, X_THREE, &r, NULL, NULL); // 2^16000 rem 3 == 1
	check(eq_x80(r, X_ONE) && rd16(SANE_ENV) == 0, "2^16000 rem 3 == 1 exact");
	op_bin(ctx, 0, FX | OP_REM, X_PINF, X_ONE, &r, NULL, NULL);
	check(r.se == 0x7FFFu && r.man == 0x4009000000000000ULL && rd16(SANE_ENV) == EXC_INV, "Inf rem 1 == NAN(9) + INV");

	// FSQRT, FRINT, FTINT, FNEG, FABS, FCPYSGN, FSCALB, FLOGB, FNEXT
	op_un(ctx, 0, FX | OP_SQRT, (x80){ 0x4001u, 0x8000000000000000ULL }, &r); // 4.0
	check(eq_x80(r, X_TWO) && rd16(SANE_ENV) == 0, "sqrt(4) == 2");
	check(rd32(REGS + 32 + 4 * 7) == STACK, "unary Pack4 pops 6 bytes of args plus return address");
	op_un(ctx, 0, FX | OP_SQRT, X_M0, &r);
	check(eq_x80(r, X_M0) && rd16(SANE_ENV) == 0, "sqrt(-0) == -0");
	op_un(ctx, 0, FX | OP_SQRT, X_MONE, &r);
	check(r.se == 0x7FFFu && r.man == 0x4001000000000000ULL && rd16(SANE_ENV) == EXC_INV, "sqrt(-1) == NAN(1) + INV");

	op_un(ctx, RND_NEAR, FX | OP_RINT, (x80){ 0x4000u, 0xA000000000000000ULL }, &r); // 2.5
	check(eq_x80(r, X_TWO) && rd16(SANE_ENV) == EXC_INEX, "rint(2.5) == 2 + INEX");
	op_un(ctx, RND_DOWN, FX | OP_TINT, (x80){ 0xBFFEu, 0x8000000000000000ULL }, &r); // -0.5
	check(eq_x80(r, X_M0) && rd16(SANE_ENV) == (RND_DOWN | EXC_INEX), "tint(-0.5) in downward == -0");

	op_un(ctx, 0, FX | OP_NEG, X_SNAN, &r);
	check(eq_x80(r, (x80){ 0xFFFFu, X_SNAN.man }) && rd16(SANE_ENV) == 0, "FNEG SNaN flips sign, raises no flags");
	op_un(ctx, 0, FX | OP_ABS, (x80){ 0xFFFFu, X_SNAN.man }, &r);
	check(eq_x80(r, X_SNAN) && rd16(SANE_ENV) == 0, "FABS -SNaN clears sign, raises no flags");

	// FCPYSGN: copies sign of DST (6(sp)) onto SRC (10(sp))
	wr_x80(DST_A, X_MONE);
	wr_x80(SRC_A, X_FIVE);
	run_bin(ctx, 0, FX | OP_CPYSGN, DST_A, SRC_A, NULL, NULL);
	check(eq_x80(rd_x80(SRC_A), (x80){ 0xC001u, 0xA000000000000000ULL }) && eq_x80(rd_x80(DST_A), X_MONE),
		"FCPYSGN copies DST sign onto SRC");

	// FSCALB & FLOGB
	wr_x80(DST_A, X_THREE);
	wr16(SRC_A, (uint16_t)-2);
	run_bin(ctx, 0, FX | OP_SCALB, DST_A, SRC_A, NULL, NULL);
	check(eq_x80(rd_x80(DST_A), (x80){ 0x3FFEu, 0xC000000000000000ULL }) && rd16(SANE_ENV) == 0,
		"scalb(-2, 3) == 0.75");
	op_un(ctx, 0, FX | OP_LOGB, X_MINDEN, &r);
	check(eq_x80(r, (x80){ 0xC00Du, 0x807C000000000000ULL }) && rd16(SANE_ENV) == 0,
		"logb(2^-16446) == -16446");
	op_un(ctx, 0, FX | OP_LOGB, X_P0, &r);
	check(eq_x80(r, X_MINF) && rd16(SANE_ENV) == EXC_DIV0, "logb(0) == -Inf + DIV0");

	// FNEXT (SRC modified toward DST)
	wr32(SRC_A, 0x00000000u); // +0.0f
	wr32(DST_A, 0xBF800000u); // -1.0f
	run_bin(ctx, 0, FS | OP_NEXT, DST_A, SRC_A, NULL, NULL);
	check(rd32(SRC_A) == 0x80000001u && rd16(SANE_ENV) == (EXC_UNFL | EXC_INEX), "nextSingle(+0, -1) == -subnormal + UNFL|INEX");

	wr32(SRC_A, 0x7F7FFFFFu); // +FLT_MAX
	wr32(DST_A, 0x7F800000u); // +Inf
	run_bin(ctx, 0, FS | OP_NEXT, DST_A, SRC_A, NULL, NULL);
	check(rd32(SRC_A) == 0x7F800000u && rd16(SANE_ENV) == (EXC_OVFL | EXC_INEX), "nextSingle(FLT_MAX, +Inf) == +Inf + OVFL|INEX");

	wr_x80(SRC_A, X_MAXDEN);
	wr_x80(DST_A, X_PINF);
	run_bin(ctx, 0, FX | OP_NEXT, DST_A, SRC_A, NULL, NULL);
	check(eq_x80(rd_x80(SRC_A), X_E0NORM) && rd16(SANE_ENV) == 0, "nextExt(maxDenorm, +Inf) == 0x0000:8000... (no UNFL)");
	wr_x80(SRC_A, X_E0NORM);
	wr_x80(DST_A, X_P0);
	run_bin(ctx, 0, FX | OP_NEXT, DST_A, SRC_A, NULL, NULL);
	check(eq_x80(rd_x80(SRC_A), X_MAXDEN) && rd16(SANE_ENV) == (EXC_UNFL | EXC_INEX),
		"nextExt(0x0000:8000..., 0) == maxDenorm + UNFL|INEX");
	wr64(SRC_A, 0x7FEFFFFFFFFFFFFFULL); // DBL_MAX
	wr64(DST_A, 0x7FF0000000000000ULL); // +Inf
	run_bin(ctx, 0, FD | OP_NEXT, DST_A, SRC_A, NULL, NULL);
	check(rd64(SRC_A) == 0x7FF0000000000000ULL && rd16(SANE_ENV) == (EXC_OVFL | EXC_INEX),
		"nextDouble(DBL_MAX, +Inf) == +Inf + OVFL|INEX");
}

static void test_fallbacks_models_and_faults(m68k_ctx* ctx)
{
	x80 r;
	uint16_t sr = 0;

	// Unassigned opcodes, unsupported format/op pairs and the reserved precision fall through untouched
	const uint16_t unimpl_ops[] = {
		0x001Du, 0x0020u, 0x1800u, 0x4000u, FS | OP_NEG, FD | OP_SQRT, FI | OP_CPYSGN, FI | OP_NEXT,
	};
	for (size_t i = 0; i < sizeof(unimpl_ops) / 2; i++)
	{
		wr_x80(DST_A, X_ONE);
		wr_x80(SRC_A, X_TWO);
		const uint32_t ev = run_bin(ctx, 0, unimpl_ops[i], DST_A, SRC_A, &sr, NULL);
		check(ev == M68K_EVENT(M68K_EVENT_NATIVE, SANE_STUB) && rd32(REGS + 32 + 4 * 7) == STACK - 14
			&& eq_x80(rd_x80(DST_A), X_ONE) && eq_x80(rd_x80(SRC_A), X_TWO),
			"unassigned or unsupported-format opword returns M68K_EVENT_NATIVE untouched");
	}
	check(op_bin(ctx, PRE_RESV, FX | OP_ADD, X_ONE, X_TWO, &r, NULL, NULL) == M68K_EVENT(M68K_EVENT_NATIVE, SANE_STUB)
		&& rd32(REGS + 32 + 4 * 7) == STACK - 14 && eq_x80(r, X_ONE) && rd16(SANE_ENV) == PRE_RESV,
		"reserved precision 0x0060 falls through untouched");
	// an enabled halt with no halt vector set goes on as if it were not enabled (a halt with a vector is tested in m68k_sane_pack.c)
	check(op_bin(ctx, 0x0008u, FX | OP_DIV, X_ONE, X_P0, &r, NULL, NULL) == M68K_EVENT(M68K_EVENT_RETURN, 0)
		&& eq_x80(r, X_PINF) && rd16(SANE_ENV) == (0x0008u | EXC_DIV0), "enabled div0 halt without a halt vector completes");

	// Guest fault on bad src pointer rolls back SP/PC and leaves dst and env untouched
	wr_x80(DST_A, X_ONE);
	const uint32_t bad = 0x50000000u;
	const uint32_t fev = run_bin(ctx, RND_UP, FX | OP_ADD, DST_A, bad, NULL, NULL);
	check(fev == M68K_EVENT(M68K_EVENT_FAULT, 2) && m68k_fault_address(ctx) == bad
		&& rd32(REGS + 64) == STUB(SANE_STUB) && rd32(REGS + 32 + 4 * 7) == STACK - 14
		&& eq_x80(rd_x80(DST_A), X_ONE) && rd16(SANE_ENV) == RND_UP,
		"bad src pointer faults cleanly with rolled-back SP/PC and unchanged dst/env");

	// Direct entry at stub PC also keeps original entry PC on bad src fault
	wr_x80(DST_A, X_ONE);
	wr16(SANE_ENV, RND_UP);
	wr32(STACK - 14u, CODE);
	wr16(STACK - 10u, FX | OP_ADD);
	wr32(STACK - 8u, DST_A);
	wr32(STACK - 4u, bad);
	init_regs(STACK - 14u);
	wr32(REGS + 64, STUB(SANE_STUB));
	const uint32_t dev = m68k_run(ctx, REGS, 0);
	check(dev == M68K_EVENT(M68K_EVENT_FAULT, 2) && m68k_fault_address(ctx) == bad
		&& rd32(REGS + 64) == STUB(SANE_STUB) && rd32(REGS + 32 + 4 * 7) == STACK - 14
		&& eq_x80(rd_x80(DST_A), X_ONE) && rd16(SANE_ENV) == RND_UP,
		"direct stub fault preserves entry PC, SP, dst and env");

	// Unmapped dst pointer read fault and read-only dst write fault
	wr_x80(SRC_A, X_THREE);
	const uint32_t dfev = run_bin(ctx, RND_DOWN, FX | OP_ADD, bad, SRC_A, NULL, NULL);
	check(dfev == M68K_EVENT(M68K_EVENT_FAULT, 2) && m68k_fault_address(ctx) == bad
		&& rd32(REGS + 64) == STUB(SANE_STUB) && rd32(REGS + 32 + 4 * 7) == STACK - 14
		&& rd16(SANE_ENV) == RND_DOWN, "unmapped dst pointer faults cleanly with rolled-back state");

	const size_t page = (size_t)sysconf(_SC_PAGESIZE);
	const uint32_t ro_dst = DATA + 0x20000u;
	wr_x80(ro_dst, X_ONE);
	wr_x80(SRC_A, X_THREE);
	check(mprotect((void*)(uintptr_t)ro_dst, page, PROT_READ) == 0, "protecting dst page read-only");
	const uint32_t wfev = run_bin(ctx, RND_UP, FX | OP_DIV, ro_dst, SRC_A, NULL, NULL);
	check(wfev == M68K_EVENT(M68K_EVENT_FAULT, 2 | M68K_FAULT_WRITE) && m68k_fault_address(ctx) == ro_dst
		&& rd32(REGS + 64) == STUB(SANE_STUB) && rd32(REGS + 32 + 4 * 7) == STACK - 14
		&& eq_x80(rd_x80(ro_dst), X_ONE) && rd16(SANE_ENV) == RND_UP,
		"read-only dst write faults cleanly without mutating PC, SP, dst or env flags");
	check(mprotect((void*)(uintptr_t)ro_dst, page, PROT_READ | PROT_WRITE) == 0, "restoring dst page permissions");

	// Works on 68000 (no hardware FPU)
	m68k_ctx* m000 = m68k_create(M68K_MODEL_68000, LOWMEM, STUBS, NSTUBS);
	check(m000 != NULL && m68k_set_stub(m000, SANE_STUB, M68K_STUB_PACK4) == 1, "68000 binds Pack4 stub");
	if (m000)
	{
		check(op_bin(m000, 0, FX | OP_ADD, X_TWO, X_THREE, &r, NULL, NULL) == M68K_EVENT(M68K_EVENT_RETURN, 0)
			&& eq_x80(r, X_FIVE), "Pack4 works on 68000 without FPU");
		op_bin(m000, 0, FX | OP_CMP, X_TWO, X_FIVE, NULL, &sr, NULL);
		check((sr & 0x1Fu) == 0x19u, "Pack4 FCMP works on 68000");
		m68k_destroy(m000);
	}
}

static uint64_t fnv_u64(uint64_t h, uint64_t v)
{
	for (int i = 0; i < 8; i++)
		h = (h ^ ((v >> (i * 8)) & 0xFFu)) * 1099511628211ULL;
	return h;
}

static void test_checksum(m68k_ctx* ctx)
{
	const x80 vecs[] = {
		X_P0, X_M0, X_ONE, X_MONE, X_HALF, X_THREE,
		{ 0xC000u, 0xA000000000000000ULL }, // -2.5
		{ 0x3FFDu, 0xAAAAAAAAAAAAAAABULL }, // ~1/3
		X_MAXFIN, X_MINNORM, X_E0NORM, X_MAXDEN, X_MINDEN,
		X_PINF, X_MINF, X_QNAN, X_SNAN,
	};
	const uint16_t rnds[] = { RND_NEAR, RND_UP, RND_DOWN, RND_ZERO };
	const uint8_t bin_ops[] = { OP_ADD, OP_SUB, OP_MUL, OP_DIV, OP_REM, OP_CMP, OP_CPX, OP_CPYSGN, OP_NEXT };
	const uint8_t un_ops[] = { OP_SQRT, OP_RINT, OP_TINT, OP_NEG, OP_ABS, OP_LOGB };
	const size_t nv = sizeof(vecs) / sizeof(vecs[0]);

	uint64_t h = 14695981039346656037ULL;
	for (size_t ri = 0; ri < 4; ri++)
	{
		for (size_t i = 0; i < nv; i++)
		{
			for (size_t k = 0; k < sizeof(un_ops); k++)
			{
				x80 r;
				check(op_un(ctx, rnds[ri], FX | un_ops[k], vecs[i], &r) == M68K_EVENT(M68K_EVENT_RETURN, 0),
					"checksum unary op returns");
				h = fnv_u64(fnv_u64(fnv_u64(h, r.se), r.man), rd16(SANE_ENV));
			}
			for (size_t j = 0; j < nv; j++)
			{
				for (size_t k = 0; k < sizeof(bin_ops); k++)
				{
					x80 r;
					uint16_t sr = 0;
					uint32_t d0 = 0;
					check(op_bin(ctx, rnds[ri], FX | bin_ops[k], vecs[i], vecs[j], &r, &sr, &d0)
						== M68K_EVENT(M68K_EVENT_RETURN, 0), "checksum binary op returns");
					h = fnv_u64(fnv_u64(fnv_u64(h, r.se), r.man), rd16(SANE_ENV));
					if (bin_ops[k] == OP_CPYSGN || bin_ops[k] == OP_NEXT)
					{
						const x80 s = rd_x80(SRC_A);
						h = fnv_u64(fnv_u64(h, s.se), s.man);
					}
					if (bin_ops[k] == OP_CMP || bin_ops[k] == OP_CPX)
						h = fnv_u64(h, sr & 0x1Fu);
					if (bin_ops[k] == OP_REM)
						h = fnv_u64(h, (int16_t)(d0 & 0xFFFFu));
				}
			}
		}
	}
	// the exception flags moved to bits 8 to 12 of the environment word (Table 22-1): the same results hash to the same value
	// with the environment word mapped to the layout that this test used before
	const uint64_t expected = 0xc9606ae6799ebe45ULL;
	if (h != expected)
		printf("FAIL: checksum got 0x%016llxULL expected 0x%016llxULL\n", (unsigned long long)h, (unsigned long long)expected);
	check(h == expected, "deterministic operand-set checksum");
}

int main(void)
{
	for (size_t i = 0; i < sizeof(bases) / sizeof(bases[0]); i++)
	{
		void* p = mmap((void*)(uintptr_t)bases[i], GUEST_SIZE, PROT_READ | PROT_WRITE,
			MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
		if (p == (void*)(uintptr_t)bases[i])
		{
			base = bases[i];
			break;
		}
		if (p != MAP_FAILED)
			munmap(p, GUEST_SIZE);
	}
	if (!base)
	{
		printf("FAIL: no guest memory\n");
		return 1;
	}
	for (uint32_t i = 0; i < NSTUBS; i++)
		wr16(STUB(i), 0x4AFC);

	m68k_ctx* ctx = m68k_create(M68K_MODEL_68030, LOWMEM, STUBS, NSTUBS);
	check(ctx != NULL, "m68k_create(68030)");
	if (!ctx)
		return 1;

	check(m68k_set_stub(NULL, SANE_STUB, M68K_STUB_PACK4) == 0, "m68k_set_stub rejects NULL");
	check(m68k_set_stub(ctx, 0, M68K_STUB_PACK4) == 0, "m68k_set_stub rejects stub 0");
	check(m68k_set_stub(ctx, NSTUBS, M68K_STUB_PACK4) == 0, "m68k_set_stub rejects out-of-range stub");
	check(m68k_set_stub(ctx, SANE_STUB, 99u) == 0, "m68k_set_stub rejects unknown kind");
	check(m68k_set_stub(ctx, SANE_STUB, M68K_STUB_PACK4) == 1, "m68k_set_stub binds Pack4");

	const uint64_t allocs = m68k_alloc_count();
	test_arith_and_formats(ctx);
	test_cmp_rem_unary_aux(ctx);
	check(m68k_alloc_count() == allocs, "SANE Pack4 allocates nothing during runs");
	test_fallbacks_models_and_faults(ctx);
	test_checksum(ctx);

	m68k_destroy(ctx);
	return failures ? 1 : 0;
}
