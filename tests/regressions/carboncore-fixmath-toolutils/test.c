/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Lubos Dolezel */
/* ToolUtils (BitTst, BitSet, BitClr, BitShift, BitOr and the other bit operations) and FixMath (the Fixed and Fract operations) on a 32-bit
   host, against what the Mathematical and Logical Utilities Reference and Inside Macintosh's Toolbox Utilities document: bit 0 is the
   high-order bit of the byte the pointer addresses, BitShift moves zeroes in and takes its distance modulo 32, the conversions round and
   saturate as written. The rounding of products and quotients is not documented (GUESS TU1 to TU3 in src/frameworks/Carbon/Classic/GUESS.tsv). */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <CarbonCore/FixMath.h>
#include <CarbonCore/ToolUtils.h>

static int checks, failures;
#define CHECK(cond) do { checks++; if (!(cond)) { printf("FAIL: %s (line %d)\n", #cond, __LINE__); failures++; } } while (0)

static void bits(void)
{
	unsigned char b[4] = { 0, 0, 0, 0 };

	BitSet(b, 0);
	CHECK(b[0] == 0x80 && b[1] == 0);
	BitSet(b, 7);
	CHECK(b[0] == 0x81);
	BitSet(b, 8);
	CHECK(b[1] == 0x80);
	BitSet(b, 31);
	CHECK(b[3] == 0x01);
	BitSet(b, 0);
	CHECK(b[0] == 0x81);  /* already set: no change */
	CHECK(BitTst(b, 0) == 1 && BitTst(b, 1) == 0 && BitTst(b, 7) == 1 && BitTst(b, 8) == 1 && BitTst(b, 9) == 0 && BitTst(b, 31) == 1);
	CHECK(BitTst(b, 24) == 0);
	BitClr(b, 0);
	CHECK(b[0] == 0x01);
	BitClr(b, 0);
	CHECK(b[0] == 0x01);
	BitClr(b, 31);
	CHECK(b[3] == 0);
	CHECK(BitTst(b, 8 * 3 + 7) == 0);
	{ unsigned char one = 0xFF; BitClr(&one, 3); CHECK(one == 0xEF); CHECK(BitTst(&one, 3) == 0 && BitTst(&one, 4) == 1); }  /* only the addressed byte is touched */

	CHECK(BitAnd(0xF0F0, 0x0FF0) == 0x00F0);
	CHECK(BitOr(0xF000, 0x000F) == 0xF00F);
	CHECK(BitXor(0xFF00, 0x0FF0) == 0xF0F0);
	CHECK(BitNot(0) == -1 && BitNot(-1) == 0 && BitNot(0x0F0F0F0F) == (long)0xF0F0F0F0);
	CHECK(BitShift(1, 4) == 0x10);
	CHECK(BitShift(0x100, -4) == 0x10);
	CHECK(BitShift((long)0x80000000u, -1) == 0x40000000);  /* zeroes shift in, not the sign */
	CHECK(BitShift(-1, -31) == 1);
	CHECK(BitShift(1, 31) == (long)0x80000000u);
	CHECK(BitShift(0x12345678, 32) == 0x12345678);  /* the distance is taken modulo 32 */
	CHECK(BitShift(0x12345678, -32) == 0x12345678);
	CHECK(BitShift(1, 33) == 2);
	CHECK(BitShift(0x40, -35) == 0x8);
	CHECK(BitShift(0x12345678, 0) == 0x12345678);
	CHECK(HiWord(0x12345678) == 0x1234 && LoWord(0x12345678) == 0x5678);
	CHECK(HiWord((long)0xFFFE0001u) == -2 && LoWord((long)0x00018000u) == -32768);
}

static void fixed(void)
{
	CHECK(Long2Fix(7) == 0x00070000 && Long2Fix(-7) == (Fixed)0xFFF90000u && Long2Fix(0) == 0);
	CHECK(Long2Fix(32767) == 0x7FFF0000);
	CHECK(Long2Fix(32768) == 0x7FFFFFFF);  /* beyond the largest Fixed: saturates, documented */
	CHECK(Long2Fix(-32768) == (Fixed)0x80000000u);
	CHECK(Long2Fix(-32769) == (Fixed)0x80000000u);
	CHECK(Long2Fix(0x7FFFFFFF) == 0x7FFFFFFF && Long2Fix((int32_t)0x80000000u) == (Fixed)0x80000000u);

	CHECK(Fix2Long(0x00028000) == 3);   /* half goes to the higher absolute value */
	CHECK(Fix2Long((Fixed)0xFFFD8000u) == -3);  /* -2.5 */
	CHECK(Fix2Long(0x00027FFF) == 2 && Fix2Long((Fixed)0xFFFD8001u) == -2);
	CHECK(Fix2Long(0x7FFFFFFF) == 32768 && Fix2Long((Fixed)0x80000000u) == -32768);
	CHECK(Fix2Long(0) == 0);

	CHECK(FixRound(0x00048000) == 5);   /* half rounds up: 4.5 gives 5 */
	CHECK(FixRound((Fixed)0xFFFC8000u) == -3);  /* -3.5 gives -3 */
	CHECK(FixRound(0x00047FFF) == 4 && FixRound((Fixed)0xFFFC7FFFu) == -4);
	CHECK(FixRound(0) == 0);
	CHECK(FixRound(0x7FFFFFFF) == 32767);  /* GUESS TU3: saturates */
	CHECK(FixRound((Fixed)0x80000000u) == -32768);

	CHECK(Fix2Frac(0x00010000) == 0x40000000);  /* 1.0 */
	CHECK(Fix2Frac(0x00018000) == 0x60000000);
	CHECK(Fix2Frac((Fixed)0xFFFF0000u) == (Fract)0xC0000000u);
	CHECK(Fix2Frac(0x00020000) == 0x7FFFFFFF);  /* 2.0 does not fit a Fract: documented saturation */
	CHECK(Fix2Frac((Fixed)0xFFFE0000u) == (Fract)0x80000000u);
	CHECK(Fix2Frac(0x7FFFFFFF) == 0x7FFFFFFF && Fix2Frac((Fixed)0x80000000u) == (Fract)0x80000000u);

	CHECK(Frac2Fix(0x40000000) == 0x00010000);  /* 1.0 */
	CHECK(Frac2Fix(0x20000000) == 0x00008000);
	CHECK(Frac2Fix((Fract)0xC0000000u) == (Fixed)0xFFFF0000u);
	CHECK(Frac2Fix(0x7FFFFFFF) == 0x00020000);  /* 2 - 2^-30 rounds to 2.0 */
	CHECK(Frac2Fix(0x00001FFF) == 0 && Frac2Fix(0x00002000) == 1);

	CHECK(FixRatio(1, 2) == 0x8000 && FixRatio(3, 2) == 0x18000 && FixRatio(-1, 4) == (Fixed)0xFFFFC000u);
	CHECK(FixRatio(1, 3) == 0x5555);
	CHECK(FixRatio(2, 3) == 0xAAAB);  /* GUESS TU1: nearest */
	CHECK(FixRatio(-1, -2) == 0x8000 && FixRatio(1, -2) == (Fixed)0xFFFF8000u);
	CHECK(FixRatio(32767, 1) == 0x7FFF0000);
	CHECK(FixRatio(-32768, 1) == (Fixed)0x80000000u);
	CHECK(FixRatio(1, 0) == 0x7FFFFFFF && FixRatio(-1, 0) == (Fixed)0x80000000u);  /* GUESS TU2 */

	CHECK(FixMul(0x00018000, 0x00020000) == 0x00030000);
	CHECK(FixMul(0x00010000, 0x12345678) == 0x12345678);  /* exact where a float would lose bits */
	CHECK(FixMul(0x7FFF0001, 0x00010000) == 0x7FFF0001);
	CHECK(FixMul(0x7FFFFFFF, 0x7FFFFFFF) == 0x7FFFFFFF);  /* overflow saturates */
	CHECK(FixMul(0x7FFFFFFF, (Fixed)0x80000000u) == (Fixed)0x80000000u);
	CHECK(FixMul((Fixed)0xFFFF0000u, 0x00030000) == (Fixed)0xFFFD0000u);
	CHECK(FixMul(0x00008000, 0x00008000) == 0x00004000);
	CHECK(FixMul(0, 0x7FFFFFFF) == 0);
	CHECK(FixMul(1, 0x8000) == 1);  /* 2^-17 rounds up (GUESS TU1) */
	CHECK(FixMul(1, 0x7FFF) == 0);

	CHECK(FixDiv(0x00030000, 0x00020000) == 0x00018000);
	CHECK(FixDiv(0x00010000, 0x00030000) == 0x5555);
	CHECK(FixDiv(0x00020000, 0x00030000) == 0xAAAB);
	CHECK(FixDiv((Fixed)0xFFFF0000u, 0x00020000) == (Fixed)0xFFFF8000u);
	CHECK(FixDiv(0x7FFFFFFF, 0x00008000) == 0x7FFFFFFF);  /* overflow saturates */
	CHECK(FixDiv(0x00010000, 0) == 0x7FFFFFFF && FixDiv((Fixed)0xFFFF0000u, 0) == (Fixed)0x80000000u && FixDiv(0, 0) == 0);

	CHECK(FracMul(0x40000000, 0x20000000) == 0x20000000);  /* 1.0 * 0.5 */
	CHECK(FracMul(0x7FFFFFFF, 0x7FFFFFFF) == 0x7FFFFFFF);  /* (2 - 2^-30)^2 is nearly 4 */
	CHECK(FracMul(0x7FFFFFFF, 0x40000000) == 0x7FFFFFFF);
	CHECK(FracMul((Fract)0x80000000u, (Fract)0x80000000u) == 0x7FFFFFFF);  /* -2 * -2 = 4 does not fit: $7FFFFFFF */
	CHECK(FracMul((Fract)0x80000000u, 0x7FFFFFFF) == (Fract)0x80000000u);  /* overflows downward: $80000000 */
	CHECK(FracMul((Fract)0xC0000000u, 0x40000000) == (Fract)0xC0000000u);

	CHECK(FracDiv(0x40000000, 0x20000000) == 0x7FFFFFFF);  /* 1.0 / 0.5 = 2.0 does not fit */
	CHECK(FracDiv(0x20000000, 0x40000000) == 0x20000000);
	CHECK(FracDiv(0x40000000, 0) == 0x7FFFFFFF);

	CHECK(FracSqrt(0x40000000) == 0x40000000);  /* sqrt(1) = 1 */
	CHECK(FracSqrt(0x10000000) == 0x20000000);  /* sqrt(0.25) = 0.5 */
	CHECK(FracSqrt(0) == 0);
	/* The argument is unsigned, and the root is the nearest Fract: the values of macOS 10.14.4 (i386) and 26.7.3 (x86_64) */
	{
		static const struct { uint32_t x, root; } roots[] = { { 1, 0x8000 }, { 2, 0xB505 }, { 3, 0xDDB4 }, { 0x20000000, 0x2D413CCD },
			{ 0x80000000u, 0x5A82799A }, { 0xFFFFFFFFu, 0x80000000u } };
		for (unsigned i = 0; i < sizeof roots / sizeof roots[0]; i++)
			CHECK((uint32_t)FracSqrt((Fract)roots[i].x) == roots[i].root);
	}

	/* FixATan2(x, y) is the angle of the point (x, y). The angles are those of macOS 10.14.4 (i386) and 26.7.3 (x86_64), which are off by one
	   from the nearest Fixed in some places. */
	{
		static const struct { int32_t x, y; Fixed angle; } angles[] = { { 65536, 0, 0 }, { 0, 65536, 102944 }, { 65536, 131072, 72558 },
			{ -65536, 65536, 154416 }, { -65536, -65536, -154416 }, { -65536, 0, 205888 }, { 1, 3, 81858 }, { 1, -3, -81858 }, { 0, 0, 0 },
			{ 1000000, 3, 0 } };
		for (unsigned i = 0; i < sizeof angles / sizeof angles[0]; i++) {
			long off = (long)FixATan2(angles[i].x, angles[i].y) - (long)angles[i].angle;
			CHECK(off >= -1 && off <= 1);
		}
	}

	/* the angle is a Fixed number of radians: sin(pi/2) is 1.0, cos(pi) is -1.0 (a Fract: 1.0 is $40000000) */
	{
		Fixed half_pi = 0x0001921F;  /* 1.5707963 * 65536 */
		Fract s = FracSin(half_pi), c = FracCos(0x0003243F);
		CHECK(s > 0x3FFFE000 && s <= 0x40000000);
		CHECK(c < (Fract)0xC0000800u && c >= (Fract)0xBFFFE000u);
		CHECK(FracSin(0) == 0 && FracCos(0) == 0x40000000);
	}
}

int main(void)
{
	bits();
	fixed();
	printf("%s: %d checks, %d failures\n", failures ? "FAILED" : "PASSED", checks, failures);
	return failures != 0;
}
