// Copyright (C) 2026 Darling contributors
//
// Host-side test of the engine-native SANE packages beyond the arithmetic of m68k_sane.c: the conversions, class, environment and halt
// control of FP68K (_Pack4), the elementary functions of Elems68K (_Pack5), and the scanner and formatter of DecStr68K (_Pack7).
// Opwords, operand order, environment word and halt frame are from the Apple Numerics Manual (2nd ed., 1988), Appendix E and chapters
// 19 to 25, and the decimal examples are those of its chapter 3. The numeric vectors were computed independently with Python's decimal
// and fractions modules (80 digits, correctly rounded to a 64-bit significand); the transcendental results are within 2 units of the
// last place of them, as the engine's functions are accurate but not always correctly rounded.
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include "emu_m68k.h"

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
#define HANDLER (base + 0x30000u)
#define STUB(n) (STUBS + 2u * (n))
#define S_FP 4u
#define S_ELEMS 5u
#define S_DECSTR 7u
#define S_HALT 8u
#define SANE_ENV 0x0A4Au
#define SANE_HV 0x0A4Cu

#define HI(a) ((uint16_t)((a) >> 16))
#define LO(a) ((uint16_t)(a))

#define FX 0x0000u
#define FD 0x0800u
#define FS 0x1000u
#define FI 0x2000u
#define FL 0x2800u
#define FC 0x3000u

// exception flags and halts of the environment word
#define XINV  0x0100u
#define XUNFL 0x0200u
#define XOVFL 0x0400u
#define XDIV0 0x0800u
#define XINEX 0x1000u
#define HINV  0x0001u
#define HDIV0 0x0008u
#define HOVFL 0x0004u
// rounding precision double and single (Table 22-1)
#define PDBL  0x0020u
#define PSGL  0x0040u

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

static uint8_t* host(uint32_t a) { return a < M68K_LOWMEM_SIZE ? (uint8_t*)(uintptr_t)(LOWMEM + a) : (uint8_t*)(uintptr_t)a; }
static uint16_t rd16(uint32_t a) { uint16_t v; memcpy(&v, host(a), 2); return __builtin_bswap16(v); }
static uint32_t rd32(uint32_t a) { uint32_t v; memcpy(&v, host(a), 4); return __builtin_bswap32(v); }
static uint64_t rd64(uint32_t a) { return ((uint64_t)rd32(a) << 32) | rd32(a + 4); }
static void wr8(uint32_t a, uint8_t v) { *host(a) = v; }
static void wr16(uint32_t a, uint16_t v) { v = __builtin_bswap16(v); memcpy(host(a), &v, 2); }
static void wr32(uint32_t a, uint32_t v) { v = __builtin_bswap32(v); memcpy(host(a), &v, 4); }
static void wr64(uint32_t a, uint64_t v) { wr32(a, (uint32_t)(v >> 32)); wr32(a + 4, (uint32_t)v); }
static x80 rd_x(uint32_t a) { return (x80){ rd16(a), rd64(a + 2) }; }
static void wr_x(uint32_t a, x80 v) { wr16(a, v.se); wr64(a + 2, v.man); }
static int eq_x(x80 a, x80 b) { return a.se == b.se && a.man == b.man; }

static void put_words(uint32_t at, const uint16_t* w, size_t n)
{
	for (size_t i = 0; i < n; i++)
		wr16(at + 2u * (uint32_t)i, w[i]);
}
#define PUT(at, ...) do { const uint16_t w_[] = { __VA_ARGS__ }; put_words(at, w_, sizeof(w_) / 2); } while (0)

static m68k_ctx* ctx;
static uint16_t last_sr;
static uint32_t last_d0;

// Calls a package: the addresses are given in the order they are pushed (the first is pushed first, the last is on top).
static uint32_t call(uint32_t stub, uint16_t op, int n, const uint32_t* a)
{
	uint32_t at = CODE;
	for (int i = 0; i < n; i++)
	{
		PUT(at, 0x4879, HI(a[i]), LO(a[i]));
		at += 6;
	}
	PUT(at, 0x3F3C, op, 0x4EB9, HI(STUB(stub)), LO(STUB(stub)),
		0x40F9, HI(DATA + 0x100), LO(DATA + 0x100),
		0x4EF9, HI(STUB(0)), LO(STUB(0)));
	memset((void*)(uintptr_t)REGS, 0, sizeof(struct m68k_regs));
	wr32(REGS + 32 + 4 * 7, STACK);
	wr32(REGS + 64, CODE);
	wr16(REGS + 68, 0x2000);
	wr32(REGS + 76, STACK);
	wr32(REGS, 0x12340000u);
	const uint32_t ev = m68k_run(ctx, REGS, 0);
	last_sr = rd16(DATA + 0x100);
	last_d0 = rd32(REGS);
	return ev;
}
#define DONE M68K_EVENT(M68K_EVENT_RETURN, 0)

static int fp1(uint16_t op, uint32_t dst) { return call(S_FP, op, 1, &dst) == DONE; }
static int fp2(uint16_t op, uint32_t src, uint32_t dst) { uint32_t a[2] = { src, dst }; return call(S_FP, op, 2, a) == DONE; }

#define A (DATA + 0x000u)
#define B (DATA + 0x020u)
#define C (DATA + 0x040u)
#define T (DATA + 0x200u)

static uint16_t env(void) { return rd16(SANE_ENV); }
static void setenv_(uint16_t e) { wr16(SANE_ENV, e); }

static const x80 X_ONE = { 0x3FFFu, 0x8000000000000000ULL };
static const x80 X_TWO = { 0x4000u, 0x8000000000000000ULL };
static const x80 X_THIRD = { 0x3FFDu, 0xAAAAAAAAAAAAAAABULL };
static const x80 X_TENTH = { 0x3FFBu, 0xCCCCCCCCCCCCCCCDULL };
static const x80 X_PT314 = { 0x4000u, 0xC8F5C28F5C28F5C3ULL };
static const x80 X_PINF = { 0x7FFFu, 0 };
static const x80 X_M0 = { 0x8000u, 0 };
static const x80 X_QNAN = { 0x7FFFu, 0x4021000000000000ULL };
static const x80 X_SNAN = { 0x7FFFu, 0x0011000000000000ULL };

// the distance in units of the last place of two extended numbers of the same sign and binade (or adjacent ones)
static int64_t ulps(x80 a, x80 b)
{
	if (a.se != b.se)
		return a.se > b.se ? ((int64_t)(a.se - b.se) << 40) : -((int64_t)(b.se - a.se) << 40);
	return (int64_t)(a.man - b.man);
}
static int near_x(x80 got, x80 want) { int64_t d = ulps(got, want); return d >= -2 && d <= 2; }

static void test_conversions(void)
{
	// X to single, double: 1/3 rounds to nearest; an overflow and a tiny value raise the flags of Table E-13
	setenv_(0);
	wr_x(A, X_THIRD);
	check(fp2(FS | 0x10, A, B) && rd32(B) == 0x3EAAAAABu && env() == XINEX, "FX2S 1/3 == 0x3EAAAAAB, inexact");
	setenv_(0);
	check(fp2(FD | 0x10, A, B) && rd64(B) == 0x3FD5555555555555ULL && env() == XINEX, "FX2D 1/3 == 0x3FD5555555555555, inexact");
	setenv_(0x2000u);
	check(fp2(FS | 0x10, A, B) && rd32(B) == 0x3EAAAAABu, "FX2S upward");
	setenv_(0x4000u);
	check(fp2(FS | 0x10, A, B) && rd32(B) == 0x3EAAAAAAu, "FX2S downward");
	setenv_(0);
	wr_x(A, (x80){ 0x40C7u, 0x8000000000000000ULL });
	check(fp2(FS | 0x10, A, B) && rd32(B) == 0x7F800000u && env() == (XOVFL | XINEX), "FX2S 2^200 == +Inf, overflow and inexact");
	setenv_(0);
	wr_x(A, (x80){ 0x3F37u, 0x8000000000000000ULL });
	check(fp2(FS | 0x10, A, B) && rd32(B) == 0 && env() == (XUNFL | XINEX), "FX2S 2^-200 == 0, underflow and inexact");
	setenv_(0);
	wr_x(A, X_TWO);
	check(fp2(FX | 0x10, A, B) && eq_x(rd_x(B), X_TWO) && env() == 0, "FX2X copies");

	// X to integer, longint, comp: rounded by the rounding direction; what does not fit is invalid
	wr_x(A, (x80){ 0x4000u, 0xA000000000000000ULL }); // 2.5
	check(fp2(FI | 0x10, A, B) && rd16(B) == 2 && env() == XINEX, "FX2I 2.5 == 2 (to even), inexact");
	setenv_(0x2000u);
	check(fp2(FI | 0x10, A, B) && rd16(B) == 3, "FX2I 2.5 upward == 3");
	setenv_(0x6000u);
	check(fp2(FL | 0x10, A, B) && rd32(B) == 2, "FX2L 2.5 toward zero == 2");
	setenv_(0);
	wr_x(A, (x80){ 0x400Eu, 0x9C40000000000000ULL }); // 40000
	check(fp2(FI | 0x10, A, B) && rd16(B) == 0x8000u && env() == XINV, "FX2I 40000 == $8000, invalid");
	setenv_(0);
	wr_x(A, (x80){ 0xC00Eu, 0x8000000000000000ULL }); // -32768
	check(fp2(FI | 0x10, A, B) && rd16(B) == 0x8000u && env() == 0, "FX2I -32768 fits");
	setenv_(0);
	wr_x(A, (x80){ 0x401Eu, 0x8000000000000000ULL }); // 2^31
	check(fp2(FL | 0x10, A, B) && rd32(B) == 0x80000000u && env() == XINV, "FX2L 2^31 == $80000000, invalid");
	setenv_(0);
	wr_x(A, (x80){ 0x400Fu, 0xF120400000000000ULL }); // 123456.5
	check(fp2(FL | 0x10, A, B) && rd32(B) == 0x1E240u && env() == XINEX, "FX2L 123456.5 == 123456 (to even)");
	setenv_(0);
	wr_x(A, (x80){ 0x403Du, 0x8000000000000000ULL }); // 2^62
	check(fp2(FC | 0x10, A, B) && rd64(B) == 0x4000000000000000ULL && env() == 0, "FX2C 2^62");
	setenv_(0);
	wr_x(A, (x80){ 0xC03Eu, 0x8000000000000000ULL }); // -2^63 is the comp NaN
	check(fp2(FC | 0x10, A, B) && rd64(B) == 0x8000000000000000ULL && env() == XINV, "FX2C -2^63 is not a comp: invalid");
	setenv_(0);
	wr_x(A, X_PINF);
	check(fp2(FL | 0x10, A, B) && rd32(B) == 0x80000000u && env() == XINV, "FX2L +Inf invalid");

	// to extended, from every format
	setenv_(0);
	wr64(A, 0x3FF8000000000000ULL);
	check(fp2(FD | 0x0E, A, B) && eq_x(rd_x(B), (x80){ 0x3FFFu, 0xC000000000000000ULL }) && env() == 0, "FD2X 1.5");
	wr32(A, 0xBF800000u);
	check(fp2(FS | 0x0E, A, B) && eq_x(rd_x(B), (x80){ 0xBFFFu, 0x8000000000000000ULL }), "FS2X -1");
	wr32(A, 0x80000000u);
	check(fp2(FS | 0x0E, A, B) && eq_x(rd_x(B), X_M0), "FS2X -0 keeps its sign");
	wr16(A, (uint16_t)-7);
	check(fp2(FI | 0x0E, A, B) && eq_x(rd_x(B), (x80){ 0xC001u, 0xE000000000000000ULL }), "FI2X -7");
	wr32(A, 100000u);
	check(fp2(FL | 0x0E, A, B) && eq_x(rd_x(B), (x80){ 0x400Fu, 0xC350000000000000ULL }), "FL2X 100000");
	wr64(A, 0xFFFFFFFFFFFFFFFFULL);
	check(fp2(FC | 0x0E, A, B) && eq_x(rd_x(B), (x80){ 0xBFFFu, 0x8000000000000000ULL }), "FC2X -1");
	wr64(A, 0x8000000000000000ULL);
	check(fp2(FC | 0x0E, A, B) && rd_x(B).se == 0x7FFFu && ((rd_x(B).man >> 48) & 0xFF) == 20 && env() == 0, "FC2X comp NaN is NaN(20), no exception");
	setenv_(0);
	wr64(A, 0x7FF0000000000001ULL);
	check(fp2(FD | 0x0E, A, B) && rd_x(B).se == 0x7FFFu && (rd_x(B).man & (1ULL << 62)) && env() == XINV, "FD2X signaling NaN is quieted and invalid");
	wr_x(A, X_QNAN);
	setenv_(0);
	check(fp2(FX | 0x0E, A, B) && eq_x(rd_x(B), X_QNAN) && env() == 0, "FX2X (opcode $000E) copies a NaN, no exception");
}

// The rounding precision (Apple Numerics Manual, Ch. 7, "Rounding precision"): conversions to extended, and to double under
// single precision, are rounded to it; the conversions to single, integers and comp are not affected. Expected values were
// rounded to nearest with Python's fractions module.
static void test_rounding_precision(void)
{
	const x80 ext_2p24 = { 0x4017u, 0x8000000000000000ULL };

	setenv_(PSGL);
	wr32(A, 16777217u);
	check(fp2(FL | 0x0E, A, B) && eq_x(rd_x(B), ext_2p24) && env() == (PSGL | XINEX), "FL2X 2^24+1 under single precision rounds to 2^24");
	setenv_(PDBL);
	check(fp2(FL | 0x0E, A, B) && eq_x(rd_x(B), (x80){ 0x4017u, 0x8000008000000000ULL }) && env() == PDBL, "FL2X 2^24+1 under double precision is exact");
	wr64(A, (1ULL << 57) + 1);
	for (uint16_t p = PDBL; p <= PSGL; p += PSGL - PDBL)
	{
		setenv_(p);
		check(fp2(FC | 0x0E, A, B) && eq_x(rd_x(B), (x80){ 0x4038u, 0x8000000000000000ULL }) && env() == (p | XINEX),
			"FC2X 2^57+1 under single and double precision rounds to 2^57");
	}
	setenv_(PSGL);
	wr64(A, 0x3FD5555555555555ULL);
	check(fp2(FD | 0x0E, A, B) && eq_x(rd_x(B), (x80){ 0x3FFDu, 0xAAAAAB0000000000ULL }) && env() == (PSGL | XINEX), "FD2X 1/3 under single precision");
	setenv_(PDBL);
	check(fp2(FD | 0x0E, A, B) && eq_x(rd_x(B), (x80){ 0x3FFDu, 0xAAAAAAAAAAAAA800ULL }) && env() == PDBL, "FD2X 1/3 under double precision is exact");
	setenv_(PSGL | 0x2000u);
	wr64(A, 0xBFD5555555555555ULL);
	check(fp2(FD | 0x0E, A, B) && eq_x(rd_x(B), (x80){ 0xBFFDu, 0xAAAAAA0000000000ULL }), "FD2X -1/3 under single precision honors the rounding direction");

	// the extended source is rounded too, the zero, the infinity and the NaN are not changed
	setenv_(PSGL);
	wr_x(A, X_THIRD);
	check(fp2(FX | 0x10, A, B) && eq_x(rd_x(B), (x80){ 0x3FFDu, 0xAAAAAB0000000000ULL }) && env() == (PSGL | XINEX), "FX2X 1/3 under single precision");
	wr_x(A, X_M0);
	check(fp2(FX | 0x0E, A, B) && eq_x(rd_x(B), X_M0), "FX2X -0 under single precision");
	wr_x(A, X_QNAN);
	setenv_(PSGL);
	check(fp2(FX | 0x0E, A, B) && eq_x(rd_x(B), X_QNAN) && env() == PSGL, "FX2X NaN under single precision");

	// FX2D rounds to single precision first, and overflows as a single
	setenv_(PSGL);
	wr_x(A, X_THIRD);
	check(fp2(FD | 0x10, A, B) && rd64(B) == 0x3FD5555560000000ULL && env() == (PSGL | XINEX), "FX2D 1/3 under single precision == 0x3FD5555560000000");
	setenv_(PSGL);
	wr_x(A, (x80){ 0x40C7u, 0x8000000000000000ULL });
	check(fp2(FD | 0x10, A, B) && rd64(B) == 0x7FF0000000000000ULL && env() == (PSGL | XOVFL | XINEX), "FX2D 2^200 under single precision overflows");
	setenv_(PDBL);
	check(fp2(FD | 0x10, A, B) && rd64(B) == 0x4C70000000000000ULL && env() == PDBL, "FX2D 2^200 under double precision is exact");
	setenv_(PSGL);
	wr_x(A, X_THIRD);
	check(fp2(FS | 0x10, A, B) && rd32(B) == 0x3EAAAAABu && env() == (PSGL | XINEX), "FX2S under single precision is the same as always");
	setenv_(PDBL);
	check(fp2(FS | 0x10, A, B) && rd32(B) == 0x3EAAAAABu, "FX2S under double precision is not rounded twice");
	setenv_(PSGL);
	wr_x(A, (x80){ 0x400Fu, 0xF120400000000000ULL }); // 123456.5
	check(fp2(FL | 0x10, A, B) && rd32(B) == 0x1E240u && env() == (PSGL | XINEX), "FX2L 123456.5 under single precision is not rounded to 24 bits");
	setenv_(0);
}

static void test_class(void)
{
	int16_t v;
	struct { x80 x; int16_t cls; } ext[] = {
		{ X_SNAN, 1 }, { X_QNAN, 2 }, { X_PINF, 3 }, { X_M0, -4 }, { X_ONE, 5 }, { { 0x0000u, 0x0000000000000001ULL }, 6 },
		{ { 0xFFFFu, 0 }, -3 }, { { 0x8000u, 0x4000000000000000ULL }, -6 }, { { 0xC001u, 0xE000000000000000ULL }, -5 },
	};
	for (size_t i = 0; i < sizeof ext / sizeof ext[0]; i++)
	{
		wr_x(A, ext[i].x);
		wr16(B, 0x7777u);
		setenv_(0);
		v = fp2(FX | 0x1C, A, B) ? (int16_t)rd16(B) : 0;
		check(v == ext[i].cls && env() == 0, "FCLASSX class and sign");
	}
	struct { uint64_t raw; int16_t cls; } dbl[] = {
		{ 0x7FF0000000000001ULL, 1 }, { 0x7FF8000000000000ULL, 2 }, { 0x7FF0000000000000ULL, 3 }, { 0x8000000000000000ULL, -4 },
		{ 0x3FF0000000000000ULL, 5 }, { 0x0000000000000001ULL, 6 }, { 0x8000000000000001ULL, -6 },
	};
	for (size_t i = 0; i < sizeof dbl / sizeof dbl[0]; i++)
	{
		wr64(A, dbl[i].raw);
		check(fp2(FD | 0x1C, A, B) && (int16_t)rd16(B) == dbl[i].cls, "FCLASSD class and sign (a double denormal stays denormal)");
	}
	struct { uint32_t raw; int16_t cls; } sgl[] = {
		{ 0x7F800001u, 1 }, { 0x7FC00000u, 2 }, { 0xFF800000u, -3 }, { 0x00000000u, 4 }, { 0x3F800000u, 5 }, { 0x00000001u, 6 },
	};
	for (size_t i = 0; i < sizeof sgl / sizeof sgl[0]; i++)
	{
		wr32(A, sgl[i].raw);
		check(fp2(FS | 0x1C, A, B) && (int16_t)rd16(B) == sgl[i].cls, "FCLASSS class and sign");
	}
	wr64(A, 0);
	check(fp2(FC | 0x1C, A, B) && (int16_t)rd16(B) == 4, "FCLASSC zero");
	wr64(A, (uint64_t)-5);
	check(fp2(FC | 0x1C, A, B) && (int16_t)rd16(B) == -5, "FCLASSC -5 is negative normalized");
	wr64(A, 0x8000000000000000ULL);
	check(fp2(FC | 0x1C, A, B) && (int16_t)rd16(B) == -2, "FCLASSC the comp NaN is a quiet NaN");
}

static void test_environment(void)
{
	// FSETENV / FGETENV (Table E-21), with the unused bits 7 and 15 dropped
	wr16(A, 0x2140u);
	check(fp1(0x0001, A) && env() == 0x2140u, "FSETENV stores the word");
	wr16(A, 0xFFFFu);
	check(fp1(0x0001, A) && env() == 0x7F7Fu, "FSETENV drops the unused bits");
	setenv_(0x4A25u);
	wr16(A, 0);
	check(fp1(0x0003, A) && rd16(A) == 0x4A25u && env() == 0x4A25u, "FGETENV returns the word");
	check(rd32(REGS + 32 + 4 * 7) == STACK, "FGETENV pops its arguments");

	// FTESTXCP: bit index in, the flag in the high byte of the word
	setenv_(XUNFL | XINEX);
	for (uint16_t i = 0; i < 6; i++)
	{
		wr16(A, i);
		check(fp1(0x001B, A) && rd16(A) == (uint16_t)(((i == 1 || i == 4) ? 0x0100u : 0) | i), "FTESTXCP flag by index");
	}
	// FSETXCP: stimulates the exception
	setenv_(0);
	wr16(A, 2);
	check(fp1(0x0015, A) && env() == XOVFL, "FSETXCP 2 sets the overflow flag");
	// FPROCENTRY: saves the word and clears the environment; FPROCEXIT: sets it back and stimulates the raised flags
	setenv_(0x2140u | XDIV0);
	check(fp1(0x0017, A) && rd16(A) == (0x2140u | XDIV0) && env() == 0, "FPROCENTRY saves the environment and sets the default");
	setenv_(XUNFL);
	wr16(A, 0x2140u);
	check(fp1(0x0019, A) && env() == (0x2140u | XUNFL), "FPROCEXIT restores the environment and keeps the raised flags");
	// the halt vector
	wr32(A, 0x00123456u);
	check(fp1(0x0005, A) && rd32(SANE_HV) == 0x00123456u, "FSETHV");
	wr32(B, 0);
	check(fp1(0x0007, B) && rd32(B) == 0x00123456u, "FGETHV");
	wr32(A, 0);
	fp1(0x0005, A);
}

// the code of a halt handler, as in the Numerics Manual's example: it counts its calls and stores the halt exceptions of the MISC
// record, then continues as if there had been no halt
static void install_handler(void)
{
	PUT(HANDLER,
		0x52B9, HI(DATA + 0x300), LO(DATA + 0x300),       // ADDQ.L #1,(count).L
		0x226F, 0x0012,                                   // MOVEA.L 18(SP),A1: the MISC pointer
		0x33D1, HI(DATA + 0x304), LO(DATA + 0x304),       // MOVE.W (A1),(excs).L
		0x33E9, 0x0002, HI(DATA + 0x306), LO(DATA + 0x306), // MOVE.W 2(A1),(pending ccr).L
		0x205F,                                           // MOVE.L (SP)+,A0
		0xDEFC, 0x0012,                                   // ADDA.W #18,SP
		0x4ED0);                                          // JMP (A0)
	wr32(DATA + 0x300, 0);
	wr16(DATA + 0x304, 0);
	wr32(SANE_HV, HANDLER);
}

static void test_halts(void)
{
	install_handler();
	// FDIV 1 / 0 with the divide-by-zero halt: the result is delivered, the handler runs once with the halt exception, and the call returns
	setenv_(HDIV0);
	wr_x(A, X_ONE);
	wr_x(B, (x80){ 0, 0 });
	check(fp2(FX | 0x06, B, A) && eq_x(rd_x(A), X_PINF), "FDIV with a halt enabled still delivers +Inf");
	check(rd32(DATA + 0x300) == 1 && rd16(DATA + 0x304) == HDIV0, "the halt handler ran once with the divide-by-zero halt exception");
	check(env() == (HDIV0 | XDIV0), "the flag is set");
	check(rd32(REGS + 32 + 4 * 7) == STACK, "the stack is balanced after the halt");
	// the pending CCR of a comparison reaches the handler and the caller
	setenv_(HINV);
	wr_x(A, X_QNAN);
	wr_x(B, X_ONE);
	wr32(DATA + 0x300, 0);
	check(fp2(FX | 0x0A, B, A) && rd32(DATA + 0x300) == 1 && (rd16(DATA + 0x306) & 0x1F) == 0x02 && (last_sr & 0x1F) == 0x02,
		"FCPX unordered halts with CCR V, and the caller sees it");
	// no halt without the enable bit; none with a halt that is not the exception raised
	wr32(DATA + 0x300, 0);
	setenv_(HOVFL);
	wr_x(A, X_ONE);
	check(fp2(FX | 0x06, B, A) == 1 && rd32(DATA + 0x300) == 0, "a halt that is not the exception raised does not run");
	// a halt of Elems68K: exp(2^20) overflows
	setenv_(HOVFL);
	wr_x(A, (x80){ 0x4013u, 0x8000000000000000ULL });
	wr32(DATA + 0x300, 0);
	check(call(S_ELEMS, 0x0008, 1, (uint32_t[]){ A }) == DONE && rd32(DATA + 0x300) == 1 && rd16(DATA + 0x304) == HOVFL
		&& eq_x(rd_x(A), X_PINF), "FEXPX overflow halts through the vector");
	wr32(SANE_HV, 0);
	setenv_(0);
}

// the decimal record: sgn byte, an unused byte, exp word, the length byte and up to 20 digits
static void wr_dec(uint32_t a, int sgn, int16_t exp, const char* sig)
{
	memset(host(a), 0, 26);
	wr8(a, (uint8_t)sgn);
	wr16(a + 2, (uint16_t)exp);
	wr8(a + 4, (uint8_t)strlen(sig));
	memcpy(host(a + 5), sig, strlen(sig));
}
static int dec_is(uint32_t a, int sgn, int exp, const char* sig)
{
	char text[24] = { 0 };
	memcpy(text, host(a + 5), rd16(a + 4) >> 8);
	return rd16(a) >> 8 == (unsigned)sgn && (!exp || (int16_t)rd16(a + 2) == exp) && (rd16(a + 4) >> 8) == strlen(sig) && !strcmp(text, sig);
}
static void wr_form(uint32_t a, int fixed, int16_t digits)
{
	wr8(a, (uint8_t)fixed);
	wr8(a + 1, 0);
	wr16(a + 2, (uint16_t)digits);
}

static int to_dec(uint16_t fmt, uint32_t src, uint32_t dec, uint32_t form)
{
	uint32_t a[3] = { form, src, dec };
	return call(S_FP, fmt | 0x0B, 3, a) == DONE;
}

static void test_decimal(void)
{
	// binary to decimal (FX2DEC), Table E-14 and chapter 3: the digits the decform asks for, rounded to nearest, at most 19
	wr_form(C, 0, 5);
	setenv_(0);
	wr_x(A, X_TENTH);
	check(to_dec(FX, A, B, C) && dec_is(B, 0, -5, "10000") && env() == XINEX, "FX2DEC 0.1, 5 digits == 10000e-5, inexact");
	setenv_(0);
	wr_x(A, X_TWO);
	wr_form(C, 0, 3);
	check(to_dec(FX, A, B, C) && dec_is(B, 0, -2, "200") && env() == 0, "FX2DEC 2, 3 digits == 200e-2, exact");
	wr_x(A, (x80){ 0xC000u, 0x8000000000000000ULL });
	check(to_dec(FX, A, B, C) && dec_is(B, 1, -2, "200"), "FX2DEC -2 has the sign");
	wr_x(A, X_PT314);
	wr_form(C, 1, 1);
	check(to_dec(FX, A, B, C) && dec_is(B, 0, -1, "31"), "FX2DEC 3.14 fixed 1 digit == 31e-1");
	wr_form(C, 1, 4);
	check(to_dec(FX, A, B, C) && dec_is(B, 0, -4, "31400"), "FX2DEC 3.14 fixed 4 digits == 31400e-4");
	wr_x(A, (x80){ 0x4062u, 0xC9F2C9CD04674EDFULL }); // 1e30
	wr_form(C, 1, 2);
	check(to_dec(FX, A, B, C) && dec_is(B, 0, 0, "?"), "FX2DEC fixed style too large == '?'");
	wr_form(C, 0, 40);
	check(to_dec(FX, A, B, C) && rd16(B + 4) >> 8 == 19 && dec_is(B, 0, 12, "1000000000000000000"), "FX2DEC returns at most 19 digits");
	wr_form(C, 0, 6);
	wr_x(A, (x80){ 0x0000u, 0x0000000000000001ULL }); // 2^-16446, which Table 2-2 calls the smallest denormal
	setenv_(0);
	check(to_dec(FX, A, B, C) && dec_is(B, 0, -4956, "182260"), "FX2DEC of the smallest denormal == 182260e-4956");
	wr_x(A, (x80){ 0x0000u, 0x8000000000000000ULL }); // 2^-16383: an exponent field of 0 has the weight of 2^-16383
	check(to_dec(FX, A, B, C) && dec_is(B, 0, -4937, "168105"), "FX2DEC of 2^-16383 (exponent field 0) == 168105e-4937");
	wr_x(A, (x80){ 0x0001u, 0x8000000000000000ULL });
	check(to_dec(FX, A, B, C) && dec_is(B, 0, -4937, "336210"), "FX2DEC of 2^-16382 (exponent field 1) == 336210e-4937");
	wr_form(C, 0, 40);
	wr_x(A, (x80){ 0, 0 });
	check(to_dec(FX, A, B, C) && dec_is(B, 0, 0, "0"), "FX2DEC zero == '0'");
	wr_x(A, X_PINF);
	check(to_dec(FX, A, B, C) && dec_is(B, 0, 0, "I"), "FX2DEC +Inf == 'I'");
	wr_x(A, X_QNAN);
	check(to_dec(FX, A, B, C) && dec_is(B, 0, 0, "N4021000000000000"), "FX2DEC NaN == N and the hex of the significand (code in digits 3 and 4)");
	wr64(A, 0x3FB999999999999AULL); // 0.1 as a double
	wr_form(C, 0, 17);
	check(to_dec(FD, A, B, C) && dec_is(B, 0, -17, "10000000000000001"), "FD2DEC 0.1 17 digits");
	wr16(A, (uint16_t)-123);
	check(to_dec(FI, A, B, C) && dec_is(B, 1, -14, "12300000000000000"), "FI2DEC -123, 17 digits");

	// decimal to binary (FDEC2X ...), Table E-15
	setenv_(0);
	wr_dec(A, 0, -2, "314");
	check(fp2(FX | 0x09, A, B) && eq_x(rd_x(B), X_PT314) && env() == XINEX, "FDEC2X 314e-2 == 3.14, rounded once, inexact");
	wr_dec(A, 0, -1, "5");
	setenv_(0);
	check(fp2(FX | 0x09, A, B) && eq_x(rd_x(B), (x80){ 0x3FFEu, 0x8000000000000000ULL }) && env() == 0, "FDEC2X 5e-1 == 0.5 exactly");
	wr_dec(A, 0, 30, "1");
	check(fp2(FX | 0x09, A, B) && eq_x(rd_x(B), (x80){ 0x4062u, 0xC9F2C9CD04674EDFULL }), "FDEC2X 1e30");
	wr_dec(A, 0, 4000, "1");
	check(fp2(FX | 0x09, A, B) && eq_x(rd_x(B), (x80){ 0x73E6u, 0xD1BA8323FE558C61ULL }), "FDEC2X 1e4000");
	wr_dec(A, 0, -4000, "1");
	check(fp2(FX | 0x09, A, B) && eq_x(rd_x(B), (x80){ 0x0C17u, 0x9C3D73864F3805C0ULL }), "FDEC2X 1e-4000");
	setenv_(0);
	wr_dec(A, 1, 5000, "1");
	check(fp2(FX | 0x09, A, B) && eq_x(rd_x(B), (x80){ 0xFFFFu, 0 }) && env() == (XOVFL | XINEX), "FDEC2X -1e5000 == -Inf, overflow and inexact");
	setenv_(0);
	wr_dec(A, 0, -5000, "1");
	check(fp2(FX | 0x09, A, B) && eq_x(rd_x(B), (x80){ 0, 0 }) && env() == (XUNFL | XINEX), "FDEC2X 1e-5000 == 0, underflow and inexact");
	setenv_(0);
	wr_dec(A, 0, 0, "12345678901234567890");
	check(fp2(FX | 0x09, A, B) && eq_x(rd_x(B), (x80){ 0x403Bu, 0x891087A3EF4C08A8ULL }) && env() == 0, "FDEC2X 19 digits and a zero 20th digit is exact");
	wr_dec(A, 0, 0, "12345678901234567891");
	check(fp2(FX | 0x09, A, B) && eq_x(rd_x(B), (x80){ 0x403Bu, 0x891087A3EF4C08A8ULL }) && env() == XINEX, "FDEC2X a nonzero 20th digit is only the sticky bit: inexact");
	wr_dec(A, 0, 0, "0913");
	check(fp2(FX | 0x09, A, B) && eq_x(rd_x(B), (x80){ 0, 0 }), "FDEC2X a record starting with 0 is zero");
	wr_dec(A, 1, 0, "I");
	check(fp2(FX | 0x09, A, B) && eq_x(rd_x(B), (x80){ 0xFFFFu, 0 }), "FDEC2X '-I' == -Inf");
	wr_dec(A, 0, 0, "N");
	check(fp2(FX | 0x09, A, B) && rd_x(B).se == 0x7FFFu && ((rd_x(B).man >> 48) & 0xFF) == 0x15, "FDEC2X 'N' alone is NaN(21)");
	wr_dec(A, 0, 0, "N4021000000000000");
	check(fp2(FX | 0x09, A, B) && rd_x(B).se == 0x7FFFu && ((rd_x(B).man >> 48) & 0xFF) == 0x21, "FDEC2X NaN code from the hex digits");
	wr_dec(A, 0, 0, "N15");
	check(fp2(FX | 0x09, A, B) && ((rd_x(B).man >> 48) & 0xFF) == 0x15, "FDEC2X NaN with fewer than four digits is right justified");
	// narrower destinations are rounded once from the decimal
	setenv_(0);
	wr_dec(A, 0, -1, "1");
	check(fp2(FD | 0x09, A, B) && rd64(B) == 0x3FB999999999999AULL && env() == XINEX, "FDEC2D 1e-1 == 0x3FB999999999999A");
	setenv_(0);
	check(fp2(FS | 0x09, A, B) && rd32(B) == 0x3DCCCCCDu, "FDEC2S 1e-1 == 0x3DCCCCCD");
	wr_dec(A, 0, -1, "25");
	setenv_(0);
	check(fp2(FI | 0x09, A, B) && rd16(B) == 2 && env() == XINEX, "FDEC2I 2.5 == 2");
	wr_dec(A, 0, 0, "123456789");
	setenv_(0);
	check(fp2(FL | 0x09, A, B) && rd32(B) == 123456789u && env() == 0, "FDEC2L 123456789");
	wr_dec(A, 1, 0, "40000");
	check(fp2(FI | 0x09, A, B) && rd16(B) == 0x8000u && (env() & XINV), "FDEC2I -40000 is invalid");
	wr_dec(A, 0, 0, "I");
	setenv_(0);
	check(fp2(FC | 0x09, A, B) && rd64(B) == 0x8000000000000000ULL && env() == XINV, "FDEC2C 'I' is the comp NaN and invalid");
	wr_dec(A, 0, 3, "12");
	check(fp2(FC | 0x09, A, B) && rd64(B) == 12000u, "FDEC2C 12e3");
}

// The rounding direction applies to the binary to decimal conversions (Apple Numerics Manual, Ch. 7 "Rounding direction": it
// affects all conversions except those between decimal records and strings). Expected digits worked out by hand.
static void test_decimal_rounding_direction(void)
{
	const uint16_t dir[4] = { 0x0000u, 0x2000u, 0x4000u, 0x6000u }; // nearest, upward, downward, toward zero
	const char* const name[4] = { "to nearest", "upward", "downward", "toward zero" };
	// 1/3 as 5 significant digits, and with 2 digits after the point: the digit string of the positive number
	// and of the negative one, for each direction
	const char* const f5[2][4] = { { "33333", "33334", "33333", "33333" }, { "33333", "33333", "33334", "33333" } };
	const char* const x2[2][4] = { { "33", "34", "33", "33" }, { "33", "33", "34", "33" } };
	// 0.5 with no digits after the point, and 1.5 as one significant digit
	const char* const h0[2][4] = { { "0", "1", "0", "0" }, { "0", "0", "1", "0" } };
	const char* const t1[2][4] = { { "2", "2", "1", "1" }, { "2", "1", "2", "1" } };
	for (int neg = 0; neg < 2; neg++)
		for (int d = 0; d < 4; d++)
		{
			char what[64];
			const uint16_t s = neg ? 0x8000u : 0;
			wr_x(A, (x80){ (uint16_t)(0x3FFDu | s), 0xAAAAAAAAAAAAAAABULL });
			setenv_(dir[d]);
			wr_form(C, 0, 5);
			snprintf(what, sizeof what, "FX2DEC %s1/3, 5 digits, %s", neg ? "-" : "", name[d]);
			check(to_dec(FX, A, B, C) && dec_is(B, neg, -5, f5[neg][d]) && env() == (dir[d] | XINEX), what);
			setenv_(dir[d]);
			wr_form(C, 1, 2);
			snprintf(what, sizeof what, "FX2DEC %s1/3, fixed 2, %s", neg ? "-" : "", name[d]);
			check(to_dec(FX, A, B, C) && dec_is(B, neg, -2, x2[neg][d]), what);
			wr_x(A, (x80){ (uint16_t)(0x3FFEu | s), 0x8000000000000000ULL });
			setenv_(dir[d]);
			wr_form(C, 1, 0);
			snprintf(what, sizeof what, "FX2DEC %s0.5, fixed 0, %s", neg ? "-" : "", name[d]);
			check(to_dec(FX, A, B, C) && dec_is(B, neg, 0, h0[neg][d]), what);
			wr_x(A, (x80){ (uint16_t)(0x3FFFu | s), 0xC000000000000000ULL });
			setenv_(dir[d]);
			wr_form(C, 0, 1);
			snprintf(what, sizeof what, "FX2DEC %s1.5, 1 digit, %s", neg ? "-" : "", name[d]);
			check(to_dec(FX, A, B, C) && dec_is(B, neg, 0, t1[neg][d]), what);
		}
	setenv_(0);
}

// The decimal to binary conversions are rounded to the rounding precision too, those to the integers are not
static void test_decimal_precision(void)
{
	setenv_(PSGL);
	wr_dec(A, 0, -1, "1");
	check(fp2(FX | 0x09, A, B) && eq_x(rd_x(B), (x80){ 0x3FFBu, 0xCCCCCD0000000000ULL }) && env() == (PSGL | XINEX), "FDEC2X 1e-1 under single precision");
	setenv_(PSGL);
	check(fp2(FD | 0x09, A, B) && rd64(B) == 0x3FB99999A0000000ULL && env() == (PSGL | XINEX), "FDEC2D 1e-1 under single precision is the single 0.1");
	setenv_(PDBL);
	check(fp2(FX | 0x09, A, B) && eq_x(rd_x(B), (x80){ 0x3FFBu, 0xCCCCCCCCCCCCD000ULL }) && env() == (PDBL | XINEX), "FDEC2X 1e-1 under double precision");
	setenv_(PDBL);
	check(fp2(FS | 0x09, A, B) && rd32(B) == 0x3DCCCCCDu, "FDEC2S 1e-1 under double precision is rounded once");
	wr_dec(A, 0, 0, "16777217");
	setenv_(PSGL);
	check(fp2(FL | 0x09, A, B) && rd32(B) == 16777217u && env() == PSGL, "FDEC2L 16777217 under single precision is exact");
	setenv_(0);
}

static void test_elems(void)
{
	struct { uint16_t op; x80 in; x80 want; const char* what; } t[] = {
		{ 0x0000, { 0x4000u, 0xA000000000000000ULL }, { 0x3FFEu, 0xEA9207870703BD04ULL }, "FLNX 2.5" },
		{ 0x0002, { 0x4002u, 0xA000000000000000ULL }, { 0x4000u, 0xD49A784BCD1B8AFEULL }, "FLOG2X 10" },
		{ 0x0004, { 0x3FFFu, 0x8000000000000000ULL }, { 0x3FFEu, 0xB17217F7D1CF79ACULL }, "FLNP1X 1 == ln 2" },
		{ 0x0006, { 0x4000u, 0x8000000000000000ULL }, { 0x3FFFu, 0xCAE00D1CFDEB43D0ULL }, "FLOG2P1X 2 == log2 3" },
		{ 0x0008, { 0x3FFFu, 0x8000000000000000ULL }, { 0x4000u, 0xADF85458A2BB4A9BULL }, "FEXPX 1 == e" },
		{ 0x000A, { 0x3FFEu, 0x8000000000000000ULL }, { 0x3FFFu, 0xB504F333F9DE6484ULL }, "FEXP2X 0.5" },
		{ 0x000C, { 0x3FF5u, 0x83126E978D4FDF3BULL }, { 0x3FF5u, 0x832336FDC679D030ULL }, "FEXP1X small" },
		{ 0x000E, { 0x3FFFu, 0xC000000000000000ULL }, { 0x3FFFu, 0xEA09E667F3BCC909ULL }, "FEXP21X 1.5" },
		{ 0x0018, { 0x3FFFu, 0x8000000000000000ULL }, { 0x3FFEu, 0xD76AA47848677021ULL }, "FSINX 1" },
		{ 0x001A, { 0x3FFFu, 0x8000000000000000ULL }, { 0x3FFEu, 0x8A51407DA8345C92ULL }, "FCOSX 1" },
		{ 0x001C, { 0x3FFFu, 0x8000000000000000ULL }, { 0x3FFFu, 0xC75922E5F71D2DC5ULL }, "FTANX 1" },
		{ 0x001E, { 0x3FFFu, 0x8000000000000000ULL }, { 0x3FFEu, 0xC90FDAA22168C235ULL }, "FATANX 1 == pi/4" },
	};
	for (size_t i = 0; i < sizeof t / sizeof t[0]; i++)
	{
		setenv_(0);
		wr_x(A, t[i].in);
		const int ok = call(S_ELEMS, t[i].op, 1, (uint32_t[]){ A }) == DONE;
		check(ok && near_x(rd_x(A), t[i].want), t[i].what);
		check(rd32(REGS + 32 + 4 * 7) == STACK, "Elems68K pops its arguments");
	}
	// exact results are exact
	setenv_(0);
	wr_x(A, (x80){ 0x4002u, 0x8000000000000000ULL });
	check(call(S_ELEMS, 0x0002, 1, (uint32_t[]){ A }) == DONE && eq_x(rd_x(A), (x80){ 0x4000u, 0xC000000000000000ULL }), "log2(8) == 3 exactly");
	wr_x(A, (x80){ 0x4000u, 0x8000000000000000ULL });
	check(call(S_ELEMS, 0x0006, 1, (uint32_t[]){ A }) == DONE && rd_x(A).se == 0x3FFFu && near_x(rd_x(A), (x80){ 0x3FFFu, 0xCAE00D1CFDEB43D0ULL }), "log2(1+2)");
	wr_x(A, (x80){ 0x3FFFu, 0x8000000000000000ULL });
	check(call(S_ELEMS, 0x0006, 1, (uint32_t[]){ A }) == DONE && eq_x(rd_x(A), X_ONE), "log2(1+1) == 1 exactly");
	wr_x(A, (x80){ 0, 0 });
	check(call(S_ELEMS, 0x0008, 1, (uint32_t[]){ A }) == DONE && eq_x(rd_x(A), X_ONE), "exp(0) == 1");

	// special cases of chapter 8
	setenv_(0);
	wr_x(A, (x80){ 0, 0 });
	check(call(S_ELEMS, 0x0000, 1, (uint32_t[]){ A }) == DONE && eq_x(rd_x(A), (x80){ 0xFFFFu, 0 }) && env() == XDIV0, "ln(0) == -Inf, divide by zero");
	setenv_(0);
	wr_x(A, (x80){ 0xBFFFu, 0x8000000000000000ULL });
	check(call(S_ELEMS, 0x0000, 1, (uint32_t[]){ A }) == DONE && rd_x(A).se == 0x7FFFu && ((rd_x(A).man >> 48) & 0xFF) == 36 && env() == XINV, "ln(-1) == NaN(36), invalid");
	setenv_(0);
	wr_x(A, (x80){ 0xBFFFu, 0x8000000000000000ULL });
	check(call(S_ELEMS, 0x0004, 1, (uint32_t[]){ A }) == DONE && eq_x(rd_x(A), (x80){ 0xFFFFu, 0 }) && env() == XDIV0, "ln(1 + -1) == -Inf, divide by zero");
	setenv_(0);
	wr_x(A, (x80){ 0xFFFFu, 0 });
	check(call(S_ELEMS, 0x0008, 1, (uint32_t[]){ A }) == DONE && eq_x(rd_x(A), (x80){ 0, 0 }) && env() == 0, "exp(-Inf) == 0");
	wr_x(A, (x80){ 0xFFFFu, 0 });
	check(call(S_ELEMS, 0x000C, 1, (uint32_t[]){ A }) == DONE && eq_x(rd_x(A), (x80){ 0xBFFFu, 0x8000000000000000ULL }), "expm1(-Inf) == -1");
	wr_x(A, X_PINF);
	check(call(S_ELEMS, 0x000A, 1, (uint32_t[]){ A }) == DONE && eq_x(rd_x(A), X_PINF) && env() == 0, "exp2(+Inf) == +Inf");
	setenv_(0);
	wr_x(A, (x80){ 0x4013u, 0x8000000000000000ULL });
	check(call(S_ELEMS, 0x0008, 1, (uint32_t[]){ A }) == DONE && eq_x(rd_x(A), X_PINF) && env() == (XOVFL | XINEX), "exp(2^20) overflows");
	setenv_(0);
	wr_x(A, X_PINF);
	check(call(S_ELEMS, 0x0018, 1, (uint32_t[]){ A }) == DONE && rd_x(A).se == 0x7FFFu && ((rd_x(A).man >> 48) & 0xFF) == 33 && env() == XINV, "sin(Inf) == NaN(33), invalid");
	setenv_(0);
	wr_x(A, X_QNAN);
	check(call(S_ELEMS, 0x0018, 1, (uint32_t[]){ A }) == DONE && eq_x(rd_x(A), X_QNAN) && env() == 0, "sin(NaN) keeps the NaN and its code");
	setenv_(0);
	wr_x(A, X_SNAN);
	check(call(S_ELEMS, 0x0008, 1, (uint32_t[]){ A }) == DONE && (rd_x(A).man & (1ULL << 62)) && env() == XINV, "exp(signaling NaN) is quiet, invalid");
	setenv_(0);
	wr_x(A, (x80){ 0x3FFFu, 0xC90FDAA22168C235ULL });
	check(call(S_ELEMS, 0x001C, 1, (uint32_t[]){ A }) == DONE && eq_x(rd_x(A), X_PINF), "tan(pi/2) == +Inf");
	wr_x(A, X_PINF);
	check(call(S_ELEMS, 0x001E, 1, (uint32_t[]){ A }) == DONE && eq_x(rd_x(A), (x80){ 0x3FFFu, 0xC90FDAA22168C235ULL }), "atan(+Inf) == pi/2");

	// XpwrI (the integer is the source), XpwrY, compound, annuity
	setenv_(0);
	wr_x(A, (x80){ 0x3FFFu, 0x8CCCCCCCCCCCCCCDULL });
	wr16(B, 50);
	check(call(S_ELEMS, 0x8010, 2, (uint32_t[]){ B, A }) == DONE && near_x(rd_x(A), (x80){ 0x4005u, 0xEAC81DDE5FAD7828ULL }), "XpwrI 1.1 ^ 50");
	check(rd32(REGS + 32 + 4 * 7) == STACK, "XpwrI pops 14 bytes");
	// an exponent field of 0 has the weight of 2^-16383 (as in the arithmetic): x^1 is x, and 2^-16383 ^ -1 is 2^16383
	setenv_(0);
	wr16(B, 1);
	wr_x(A, (x80){ 0x0000u, 0xC000000000000000ULL });
	check(call(S_ELEMS, 0x8010, 2, (uint32_t[]){ B, A }) == DONE && eq_x(rd_x(A), (x80){ 0x0000u, 0xC000000000000000ULL }) && env() == 0, "XpwrI x ^ 1 == x for an exponent field of 0");
	wr_x(A, (x80){ 0x0000u, 1 });
	check(call(S_ELEMS, 0x8010, 2, (uint32_t[]){ B, A }) == DONE && eq_x(rd_x(A), (x80){ 0x0000u, 1 }) && env() == 0, "XpwrI smallest denormal ^ 1 == itself");
	wr16(B, (uint16_t)-1);
	wr_x(A, (x80){ 0x0000u, 0x8000000000000000ULL });
	check(call(S_ELEMS, 0x8010, 2, (uint32_t[]){ B, A }) == DONE && eq_x(rd_x(A), (x80){ 0x7FFEu, 0x8000000000000000ULL }) && env() == 0, "XpwrI 2^-16383 ^ -1 == 2^16383");
	wr_x(A, (x80){ 0x0001u, 0x8000000000000000ULL });
	check(call(S_ELEMS, 0x8010, 2, (uint32_t[]){ B, A }) == DONE && eq_x(rd_x(A), (x80){ 0x7FFDu, 0x8000000000000000ULL }) && env() == 0, "XpwrI 2^-16382 ^ -1 == 2^16382");
	wr_x(A, (x80){ 0x3FFFu, 0x8CCCCCCCCCCCCCCDULL });
	wr16(B, (uint16_t)-7);
	check(call(S_ELEMS, 0x8010, 2, (uint32_t[]){ B, A }) == DONE && near_x(rd_x(A), (x80){ 0x3FFEu, 0x835E54977A503E00ULL }), "XpwrI 1.1 ^ -7");
	wr_x(A, (x80){ 0, 0 });
	wr16(B, 0);
	setenv_(0);
	check(call(S_ELEMS, 0x8010, 2, (uint32_t[]){ B, A }) == DONE && eq_x(rd_x(A), X_ONE) && env() == 0, "XpwrI 0 ^ 0 == 1 (the integer exponent 0 gives 1)");
	wr_x(A, X_M0);
	wr16(B, (uint16_t)-3);
	check(call(S_ELEMS, 0x8010, 2, (uint32_t[]){ B, A }) == DONE && eq_x(rd_x(A), (x80){ 0xFFFFu, 0 }) && env() == XDIV0, "XpwrI -0 ^ -3 == -Inf, divide by zero");
	setenv_(0);
	wr_x(A, X_TWO);
	wr_x(B, (x80){ 0x4001u, 0xA000000000000000ULL }); // 5
	check(call(S_ELEMS, 0x8012, 2, (uint32_t[]){ B, A }) == DONE && eq_x(rd_x(A), (x80){ 0x4004u, 0x8000000000000000ULL }) && env() == 0, "XpwrY 2 ^ 5 == 32 exactly");
	wr_x(A, (x80){ 0xC000u, 0x8000000000000000ULL }); // -2
	wr_x(B, (x80){ 0x3FFEu, 0x8000000000000000ULL }); // 0.5
	setenv_(0);
	check(call(S_ELEMS, 0x8012, 2, (uint32_t[]){ B, A }) == DONE && rd_x(A).se == 0x7FFFu && ((rd_x(A).man >> 48) & 0xFF) == 37 && env() == XINV, "XpwrY (-2) ^ 0.5 == NaN(37), invalid");
	wr_x(A, (x80){ 0, 0 });
	wr_x(B, (x80){ 0, 0 });
	setenv_(0);
	check(call(S_ELEMS, 0x8012, 2, (uint32_t[]){ B, A }) == DONE && rd_x(A).se == 0x7FFFu && env() == XINV, "XpwrY 0 ^ 0 is invalid");
	setenv_(0);
	wr_x(A, (x80){ 0x4000u, 0xA000000000000000ULL }); // 2.5
	wr_x(B, (x80){ 0x3FFFu, 0xC000000000000000ULL }); // 1.5
	check(call(S_ELEMS, 0x8012, 2, (uint32_t[]){ B, A }) == DONE && near_x(rd_x(A), (x80){ 0x4000u, 0xFCFB724C879139B4ULL }), "XpwrY 2.5 ^ 1.5");

	// compound(r, n) and annuity(r, n): the rate is pushed first, then the periods, then the destination
	setenv_(0);
	wr_x(B, (x80){ 0x3FFBu, 0xCCCCCCCCCCCCCCCDULL }); // r = 0.1
	wr_x(B + 0x10, (x80){ 0x4002u, 0xA000000000000000ULL }); // n = 10
	check(call(S_ELEMS, 0xC014, 3, (uint32_t[]){ B, B + 0x10, A }) == DONE && near_x(rd_x(A), (x80){ 0x4000u, 0xA5FFE0601811C65BULL }), "compound(0.1, 10) == 2.5937...");
	check(rd32(REGS + 32 + 4 * 7) == STACK, "compound pops 18 bytes");
	wr_x(B, (x80){ 0x3FFBu, 0xCCCCCCCCCCCCCCCDULL });
	check(call(S_ELEMS, 0xC016, 3, (uint32_t[]){ B, B + 0x10, A }) == DONE && near_x(rd_x(A), (x80){ 0x4001u, 0xC4A04B31E2870EAAULL }), "annuity(0.1, 10) == 6.1446...");
	wr_x(B, X_M0);
	setenv_(0);
	check(call(S_ELEMS, 0xC016, 3, (uint32_t[]){ B, B + 0x10, A }) == DONE && eq_x(rd_x(A), (x80){ 0x4002u, 0xA000000000000000ULL }) && env() == 0, "annuity(0, 10) == 10, no exception");
	wr_x(B, (x80){ 0xC001u, 0x8000000000000000ULL }); // r = -2
	check(call(S_ELEMS, 0xC014, 3, (uint32_t[]){ B, B + 0x10, A }) == DONE && rd_x(A).se == 0x7FFFu && ((rd_x(A).man >> 48) & 0xFF) == 38 && env() == XINV, "compound(-2, 10) == NaN(38), invalid");
	setenv_(0);
	wr_x(B, (x80){ 0xBFFFu, 0x8000000000000000ULL });
	wr_x(B + 0x10, (x80){ 0xC000u, 0x8000000000000000ULL }); // n = -2
	check(call(S_ELEMS, 0xC014, 3, (uint32_t[]){ B, B + 0x10, A }) == DONE && eq_x(rd_x(A), X_PINF) && env() == XDIV0, "compound(-1, -2) == +Inf, divide by zero");

	// RandomX: x := 7^5 x mod (2^31 - 1)  (the minimal standard generator: 1, 16807, 282475249, 1622650073)
	setenv_(0);
	wr_x(A, X_ONE);
	uint64_t want[] = { 16807u, 282475249u, 1622650073u, 984943658u };
	for (size_t i = 0; i < 4; i++)
	{
		const int ok = call(S_ELEMS, 0x0020, 1, (uint32_t[]){ A }) == DONE;
		const x80 x = rd_x(A);
		const int e = (int)x.se - 16383;
		check(ok && e >= 0 && (x.man >> (63 - e)) == want[i] && ((x.man << e) << 1) == 0, "RandomX sequence");
	}
	check(env() == 0, "RandomX on a whole seed raises nothing");
}

static void pstr(uint32_t a, const char* s)
{
	wr8(a, (uint8_t)strlen(s));
	memcpy(host(a + 1), s, strlen(s));
}

// FPSTR2DEC / FCSTR2DEC: the text at `at` from the 1-based (Pascal) or 0-based (C) index; the new index, the valid-prefix flag
static int scan(int pascal, const char* text, int index, int* out_index, int* valid)
{
	if (pascal)
		pstr(T, text);
	else
		memcpy(host(T), text, strlen(text) + 1);
	wr16(T + 0x100, (uint16_t)index);
	wr8(T + 0x110, 0xEE);
	memset(host(T + 0x120), 0, 26);
	const int ok = call(S_DECSTR, pascal ? 0x0002 : 0x0004, 4, (uint32_t[]){ T, T + 0x100, T + 0x120, T + 0x110 }) == DONE;
	*out_index = (int16_t)rd16(T + 0x100);
	*valid = *host(T + 0x110);
	return ok;
}

static void test_scanners(void)
{
	// the examples of Table 3-3 (index in, index out, value, valid prefix)
	struct { const char* text; int in; int out; int sgn; int exp; const char* sig; int valid; } t[] = {
		{ "12", 1, 3, 0, 0, "12", 1 },
		{ "12E", 1, 3, 0, 0, "12", 1 },
		{ "12E-", 1, 3, 0, 0, "12", 1 },
		{ "12E-3", 1, 6, 0, -3, "12", 1 },
		{ "12E-X", 1, 3, 0, 0, "12", 0 },
		{ "12E-3X", 1, 6, 0, -3, "12", 0 },
		{ "x12E-3", 2, 7, 0, -3, "12", 1 },
		{ "INF", 1, 4, 0, 0, "I", 1 },
		{ "  -inf", 1, 7, 1, 0, "I", 1 },
		{ "-0", 1, 3, 1, 0, "0", 1 },
		{ "+1.50E+2", 1, 9, 0, 1, "15", 1 },
		{ ".456", 1, 5, 0, -3, "456", 1 },
		{ "123.", 1, 5, 0, 0, "123", 1 },
		{ "NAN(12)", 1, 8, 0, 0, "N400C", 1 },
		{ "12345678901234567890123", 1, 24, 0, 4, "12345678901234567891", 1 },
		{ "12345678901234567890000", 1, 24, 0, 4, "1234567890123456789", 1 },
		{ "0.000", 1, 6, 0, 0, "0", 1 },
	};
	for (size_t i = 0; i < sizeof t / sizeof t[0]; i++)
	{
		int out, valid;
		const int ok = scan(1, t[i].text, t[i].in, &out, &valid);
		check(ok && out == t[i].out && valid == t[i].valid && dec_is(T + 0x120, t[i].sgn, t[i].exp, t[i].sig), t[i].text);
		check(rd32(REGS + 32 + 4 * 7) == STACK, "FPSTR2DEC pops 22 bytes");
	}
}

static int format(int fixed, int digits, int sgn, int exp, const char* sig, char* out)
{
	wr_dec(T + 0x120, sgn, (int16_t)exp, sig);
	wr_form(T + 0x140, fixed, (int16_t)digits);
	memset(host(T), 0, 100);
	const int ok = call(S_DECSTR, 0x0003, 3, (uint32_t[]){ T + 0x140, T + 0x120, T }) == DONE;
	const unsigned n = *host(T);
	memcpy(out, host(T + 1), n);
	out[n] = 0;
	return ok;
}

static void test_formatter_and_c_scanner(void)
{
	char s[128];
	// floating style: sign or space, a digit, a point, the digits, e, sign and exponent (Table 3-4); fixed style (Table 3-5)
	check(format(0, 5, 0, -2, "314", s) && !strcmp(s, " 3.1400e+0"), "FDEC2STR float 5 digits");
	check(format(0, 1, 1, 0, "5", s) && !strcmp(s, "-5e+0"), "FDEC2STR float 1 digit has no point");
	check(format(0, 3, 0, -5, "123", s) && !strcmp(s, " 1.23e-3"), "FDEC2STR float negative exponent");
	check(format(0, 2, 0, 20, "1234", s) && !strcmp(s, " 1.234e+23"), "FDEC2STR float never cuts the digits");
	check(format(1, 3, 0, -2, "314", s) && !strcmp(s, "3.140"), "FDEC2STR fixed pads with zeros");
	check(format(1, 0, 1, 0, "5", s) && !strcmp(s, "-5"), "FDEC2STR fixed with no digits has no point");
	check(format(1, 2, 0, -1, "5", s) && !strcmp(s, "0.50"), "FDEC2STR fixed 0.5");
	check(format(1, 2, 0, 3, "12", s) && !strcmp(s, "12000.00"), "FDEC2STR fixed zeros before the point");
	check(format(0, 5, 0, 0, "0", s) && !strcmp(s, " 0.0000e+0"), "FDEC2STR a zero has no power of ten");
	check(format(0, 5, 0, 0, "I", s) && !strcmp(s, " INF"), "FDEC2STR float INF has a space");
	check(format(1, 5, 1, 0, "I", s) && !strcmp(s, "-INF"), "FDEC2STR fixed -INF");
	check(format(0, 5, 0, 0, "N4021", s) && !strcmp(s, " NAN(033)"), "FDEC2STR NaN code from the third and fourth hex digits");
	check(format(0, 5, 0, 0, "N15", s) && !strcmp(s, " NAN(021)"), "FDEC2STR NaN with a short hex number");
	check(format(1, 79, 0, 0, "1", s) && !strcmp(s, "?"), "FDEC2STR needing more than 80 characters == '?'");
	check(format(1, 70, 0, 30, "1", s) && !strcmp(s, "?"), "FDEC2STR 1e30 with 70 places == '?'");
	check(rd32(REGS + 32 + 4 * 7) == STACK, "FDEC2STR pops 18 bytes");

	// FCSTR2DEC reads a C string from the 0-based index, to its end or to the end of the number
	int out, valid;
	check(scan(0, "abc 42.5e1xyz", 4, &out, &valid) && out == 10 && valid == 0 && dec_is(T + 0x120, 0, 0, "425"), "FCSTR2DEC in a text");
	check(scan(0, "12", 0, &out, &valid) && out == 2 && valid == 1 && dec_is(T + 0x120, 0, 0, "12"), "FCSTR2DEC to the end");
	check(scan(0, "xyz", 0, &out, &valid) && out == 0 && valid == 0 && rd16(T + 0x120 + 5) >> 8 == 'N', "FCSTR2DEC no number: the index stays, a NaN");
	check(scan(1, "xyz", 1, &out, &valid) && out == 1 && valid == 0, "FPSTR2DEC no number: the index stays");
	check(scan(1, "", 1, &out, &valid) && out == 1 && valid == 1, "FPSTR2DEC empty string is a valid prefix");
	check(scan(1, "IN", 1, &out, &valid) && out == 1 && valid == 1 && *host(T + 0x120 + 5) == 'N', "FPSTR2DEC 'IN' is a prefix of INF");
	// a scanned number and the formatter and the converter agree
	check(scan(1, "3.14", 1, &out, &valid) && fp2(FX | 0x09, T + 0x120, B) && eq_x(rd_x(B), X_PT314), "scan then FDEC2X");

	// the selectors of the Binary-Decimal Conversion Package (NumToString, StringToNum) are not DecStr68K's: they go on to the native stub
	check(call(S_DECSTR, 0x0000, 2, (uint32_t[]){ T, T + 0x100 }) == M68K_EVENT(M68K_EVENT_NATIVE, S_DECSTR), "Pack7 selector 0 is left to the native stub");
}

static int cmp_flags(uint16_t op, x80 dst, x80 src)
{
	wr_x(A, dst);
	wr_x(B, src);
	return fp2(op, B, A) ? (last_sr & 0x1F) : -1;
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

	const uint32_t models[] = { M68K_MODEL_68000, M68K_MODEL_68030 };
	for (size_t m = 0; m < 2; m++)
	{
		ctx = m68k_create(models[m], LOWMEM, STUBS, NSTUBS);
		check(ctx != NULL, "m68k_create");
		if (!ctx)
			return 1;
		check(m68k_set_stub(ctx, S_FP, M68K_STUB_PACK4) == 1 && m68k_set_stub(ctx, S_ELEMS, M68K_STUB_PACK5) == 1
			&& m68k_set_stub(ctx, S_DECSTR, M68K_STUB_PACK7) == 1 && m68k_set_stub(ctx, S_HALT, M68K_STUB_SANE_HALT) == 1,
			"the stubs of the SANE packages bind");
		wr16(SANE_ENV, 0);
		wr32(SANE_HV, 0);
		test_conversions();
		test_rounding_precision();
		test_class();
		test_environment();
		test_halts();
		test_decimal();
		test_decimal_precision();
		test_decimal_rounding_direction();
		test_elems();
		test_scanners();
		test_formatter_and_c_scanner();
		(void)cmp_flags;
		m68k_destroy(ctx);
	}
	if (!failures)
		printf("PASS m68k_sane_pack\n");
	return failures ? 1 : 0;
}
