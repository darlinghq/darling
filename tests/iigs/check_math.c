// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// Integer Math against slow references in 80-bit arithmetic. FracSin, FracCos, FracSqrt and FixATan2 are Darling's in a guest; elsewhere they
// come from functions of the same contract.
#include "iigs_math.h"
#include "tool_call.h"

#include <math.h>

#define TEXT (DATA + 0x100)

#ifdef __APPLE__
#include <CoreServices/CoreServices.h>
static int32_t sine(int32_t angle)
{
	return (int32_t)FracSin(angle);
}

static int32_t cosine(int32_t angle)
{
	return (int32_t)FracCos(angle);
}

static int32_t root(int32_t value)
{
	return (int32_t)FracSqrt(value);
}

static int32_t arctangent(int32_t x, int32_t y)
{
	return (int32_t)FixATan2(x, y);
}
#else
static int32_t sine(int32_t angle)
{
	return (int32_t)lrint(sin(angle / 65536.0) * (1 << 30));
}

static int32_t cosine(int32_t angle)
{
	return (int32_t)lrint(cos(angle / 65536.0) * (1 << 30));
}

/* cut off, which the call has to correct */
static int32_t root(int32_t value)
{
	uint64_t square = (uint64_t)(uint32_t)value << 30, low = 0, high = 1ull << 32;
	while (high - low > 1) {
		uint64_t middle = (low + high) / 2;
		*(middle * middle <= square ? &low : &high) = middle;
	}
	return (int32_t)(uint32_t)low;
}

static int32_t arctangent(int32_t x, int32_t y)
{
	return (int32_t)lrint(atan2(y, x) * 65536);
}
#endif

static uint64_t noise(void)
{
	static uint64_t state = 362436069362436069u;
	state ^= state << 13;
	state ^= state >> 7;
	return state ^= state << 17;
}

static int32_t number(unsigned i)
{
	static const int32_t special[] = { 0, 1, -1, 0x7fffffff, INT32_MIN, 0x8000, -0x8000, 0x7fff, 0x10000, -0x10000, 0x40000000, -0x40000000, 0x18000, -0x18000 };
	if (i < 14)
		return special[i];
	int64_t value = (int64_t)noise();
	return (int32_t)(value >> (32 + noise() % 31));
}

/* To the nearest, ties to the larger magnitude, pinned (Toolbox Reference 1, page 9-3) */
static uint32_t rounded(long double value)
{
	value = roundl(value);
	return (uint32_t)(value > INT32_MAX ? INT32_MAX : value < INT32_MIN ? INT32_MIN : (int32_t)value);
}

static uint64_t eight(void)
{
	return iigs_read(tool_answer, 4) | (uint64_t)iigs_read(tool_answer + 4, 4) << 32;
}

static void divisions(uint32_t a, uint32_t b)
{
	int16_t x = (int16_t)a, y = (int16_t)b;
	CHECK((int32_t)TOOL(0x090b, (uint16_t)x, (uint16_t)y) == x * y);
	CHECK(TOOL(0x0c0b, a, b) == a * b && eight() == (uint64_t)((int64_t)(int32_t)a * (int32_t)b));
	uint32_t got = TOOL(0x0a0b, (uint16_t)x, (uint16_t)y);
	if (y)
		CHECK((uint16_t)got == (uint16_t)(x / y) && got >> 16 == (uint16_t)(x % y) && !tool_error);
	else
		CHECK(tool_error == 0x0b01);
	got = TOOL(0x0b0b, (uint16_t)x, (uint16_t)y);
	if (y)
		CHECK((uint16_t)got == (uint16_t)x / (uint16_t)y && got >> 16 == (uint16_t)x % (uint16_t)y);
	else
		CHECK(tool_error == 0x0b01);
	TOOL(0x0d0b, a, b);
	if (b)
		CHECK(eight() == ((uint64_t)(a % b) << 32 | a / b) && !tool_error);
	else
		CHECK(tool_error == 0x0b01);
}

static void fixed_point(void)
{
	for (unsigned i = 0; i < 6000; ++i) {
		int32_t a = i < 196 ? number(i / 14) : number(i), b = i < 196 ? number(i % 14) : number(i + 1);
		uint32_t x = (uint32_t)a, y = (uint32_t)b;
		divisions(x, y);
		CHECK(TOOL(0x0f0b, x, y) == (uint32_t)(int32_t)floorl((long double)a * b / 65536 - 4294967296.0L * floorl((long double)a * b / 65536 / 4294967296.0L + 0.5L)));
		CHECK(TOOL(0x100b, x, y) == rounded((long double)a * b / (1 << 30)));
		if (b) {
			CHECK(TOOL(0x110b, x, y) == rounded((long double)a * 65536 / b));
			CHECK(TOOL(0x120b, x, y) == rounded((long double)a * (1 << 30) / b));
		}
		if ((int16_t)b) /* not rounded: the next lower number */
			CHECK(TOOL(0x0e0b, (uint16_t)a, (uint16_t)b) == rounded(floorl((long double)(int16_t)a * 65536 / (int16_t)b)));
		uint32_t whole = rounded((long double)a / 65536);
		CHECK((int16_t)TOOL(0x130b, x) == ((int32_t)whole > INT16_MAX ? INT16_MAX : (int32_t)whole));
		CHECK(TOOL(0x1b0b, x) == whole);
		CHECK(TOOL(0x1a0b, x) == rounded((long double)a * 65536));
		CHECK(TOOL(0x1c0b, x) == rounded((long double)a * 16384));
		CHECK(TOOL(0x1d0b, x) == rounded((long double)a / 16384));
		CHECK(TOOL(0x140b, x) == (uint32_t)roundl(sqrtl((long double)x * (1 << 30))));
		CHECK(TOOL(0x180b, x) == x >> 16);
		CHECK(TOOL(0x190b, x) == (uint16_t)x);
		CHECK(TOOL(0x160b, x) == (uint32_t)sine(a) && TOOL(0x150b, x) == (uint32_t)cosine(a));

		for (unsigned frac = 0; frac < 2; ++frac) {
			long double scale = frac ? 1 << 30 : 65536, stored = 0;
			TOOL(frac ? 0x1f0b : 0x1e0b, x, DATA);
			iigs_guest_read(m.memory, DATA, &stored, 10);
			CHECK(stored == a / scale);
			CHECK(TOOL(frac ? 0x210b : 0x200b, DATA) == x);
			long double other = (long double)b / (long double)(1 + i * 37 % 1000000) * (frac ? 0.001L : 1);
			iigs_guest_write(m.memory, DATA, &other, 10);
			CHECK(TOOL(frac ? 0x210b : 0x200b, DATA) == rounded(other * scale));
		}
	}
	CHECK(TOOL(0x0e0b, 2, 3) == 0xaaaa && TOOL(0x0e0b, (uint16_t)-1, 3) == 0xffffaaaa);
	CHECK(TOOL(0x110b, 2, 3) == 0xaaab);
	CHECK(TOOL(0x0e0b, 5, 0) == INT32_MAX && TOOL(0x110b, (uint32_t)-5, 0) == 0x80000000 && !tool_error);
	/* known values, with what the Mac's functions are off by */
	CHECK(abs((int)TOOL(0x160b, 0x10000) - 903522590) < 5000 && abs((int)TOOL(0x150b, 0x10000) - 580145183) < 5000);
	CHECK(TOOL(0x170b, 0x10000, 0) == 0);
	CHECK(TOOL(0x170b, 0, 0x10000) == (uint32_t)lrint(acos(0) * 65536));
	static const struct { long double value; uint32_t pinned; } far[] = { { INFINITY, INT32_MAX }, { -INFINITY, 0x80000000 }, { NAN, INT32_MAX },
		{ 1e4000L, INT32_MAX }, { -1e4000L, 0x80000000 }, { 1e-4000L, 0 }, { 0, 0 }, { -0.0L, 0 } };
	for (unsigned i = 0; i < 8; ++i) {
		long double value = i == 2 ? copysignl(NAN, 1) : far[i].value;
		iigs_guest_write(m.memory, DATA, &value, 10);
		CHECK(TOOL(0x200b, DATA) == far[i].pinned && TOOL(0x210b, DATA) == far[i].pinned);
	}
}

static void put_text(const char *text)
{
	iigs_guest_write(m.memory, TEXT, text, (uint32_t)strlen(text));
}

static bool text_is(const char *text)
{
	size_t length = strlen(text);
	return !memcmp(m.memory->ram + TEXT, text, length) && m.memory->ram[TEXT + length] == '#' && m.memory->ram[TEXT - 1] == '#';
}

static void strings(void)
{
	char wanted[32];
	for (unsigned i = 0; i < 3000; ++i) {
		uint32_t x = (uint32_t)number(i);
		unsigned length = 11 + i % 5;
		memset(m.memory->ram + TEXT - 1, '#', 40);
		TOOL(0x270b, x, TEXT, length, 1);
		snprintf(wanted, sizeof(wanted), "%*d", (int)length, (int32_t)x);
		CHECK(text_is(wanted) && !tool_error);
		CHECK(TOOL(0x290b, TEXT, length, 1) == x && !tool_error);
		memset(m.memory->ram + TEXT - 1, '#', 40);
		TOOL(0x270b, x, TEXT, length, 0);
		snprintf(wanted, sizeof(wanted), "%*u", (int)length, x);
		CHECK(text_is(wanted) && TOOL(0x290b, TEXT, length, 0) == x);
		memset(m.memory->ram + TEXT - 1, '#', 40);
		TOOL(0x260b, (uint16_t)x, TEXT, length, 0xffff);
		snprintf(wanted, sizeof(wanted), "%*d", (int)length, (int16_t)x);
		CHECK(text_is(wanted) && TOOL(0x280b, TEXT, length, 1) == (uint16_t)x);
		memset(m.memory->ram + TEXT - 1, '#', 40);
		TOOL(0x230b, x, TEXT, length);
		snprintf(wanted, sizeof(wanted), "%0*X", (int)length, x);
		CHECK(text_is(wanted) && TOOL(0x250b, TEXT, length) == x);
		TOOL(0x2a0b, (uint16_t)x);
		snprintf(wanted, sizeof(wanted), "%04X", (uint16_t)x);
		CHECK(!memcmp(tool_answer, wanted, 4));
	}
	/* a string of the exact length, and one that is too short, which is left alone */
	memset(m.memory->ram + TEXT - 1, '#', 40);
	TOOL(0x260b, 0x8000, TEXT, 6, 1);
	CHECK(text_is("-32768"));
	memset(m.memory->ram + TEXT - 1, '#', 40);
	TOOL(0x260b, 0x8000, TEXT, 5, 1);
	CHECK(tool_error == 0x0b04 && text_is(""));
	TOOL(0x220b, 0x1000, TEXT, 3);
	CHECK(tool_error == 0x0b04 && text_is(""));
	TOOL(0x260b, 0, TEXT | 0x80000000, 7, 0);
	CHECK(text_is("  zero "));
	memset(m.memory->ram + TEXT - 1, '#', 40);
	TOOL(0x270b, 0, TEXT | 0x80000000, 4, 0);
	CHECK(text_is("   0"));

	static const struct { uint16_t call; const char *text; int with_sign; uint32_t value; uint16_t error; } samples[] = {
		{ 0x280b, "65535", 0, 65535, 0 }, { 0x280b, "65536", 0, 0, 0x0b03 }, { 0x280b, "32768", 1, 0, 0x0b03 }, { 0x280b, "-32768", 1, 0x8000, 0 },
		{ 0x280b, "-32769", 1, 0, 0x0b03 }, { 0x280b, "-1", 0, 0, 0x0b02 }, { 0x280b, "  +12", 1, 12, 0 }, { 0x280b, "1x", 0, 0, 0x0b02 },
		{ 0x290b, "4294967295", 0, 0xffffffff, 0 }, { 0x290b, "4294967296", 0, 0, 0x0b03 }, { 0x290b, "99999999999999999999999999", 0, 0, 0x0b03 },
		{ 0x290b, "-2147483648", 1, 0x80000000, 0 }, { 0x240b, "ffff", 0, 0xffff, 0 }, { 0x240b, "10000", 0, 0, 0x0b03 }, { 0x240b, "fG", 0, 0, 0x0b02 },
		{ 0x250b, "00000000FfFfFfFf", 0, 0xffffffff, 0 }, { 0x250b, "100000000", 0, 0, 0x0b03 },
	};
	for (unsigned i = 0; i < sizeof(samples) / sizeof(*samples); ++i)
		for (unsigned high = 0; high < 2; ++high) {
			put_text(samples[i].text);
			for (size_t k = 0; high && k < strlen(samples[i].text); ++k)
				m.memory->ram[TEXT + k] |= 0x80;
			uint32_t got = TOOL(samples[i].call, TEXT, (uint32_t)strlen(samples[i].text), (uint32_t)samples[i].with_sign);
			CHECK(tool_error == samples[i].error && (tool_error || got == samples[i].value));
		}
	/* across the end of the memory */
	TOOL(0x290b, 0x00fffffe, 10, 0);
	CHECK(tool_error);
	TOOL(0x270b, 5, 0x00fffffe, 10, 0);
	CHECK(tool_error);
	TOOL(0x1e0b, 5, 0x00fffffe);
	CHECK(tool_error);
}

int main(void)
{
	static struct iigs_math math;
	start_machine();
#ifdef __APPLE__
	static struct iigs_sane sane;
	CHECK(iigs_arithmetic_register(&math, &sane, &dispatch));
#else
	math = (struct iigs_math){.sine = sine, .cosine = cosine, .root = root, .arctangent = arctangent};
	CHECK(iigs_math_register(&math, &dispatch));
#endif
	check_rows(0x0b, 40);
	/* It is active before a program has started it. */
	CHECK(TOOL(0x060b) == 0xffff && TOOL(0x040b) == 0x0300);
	TOOL(0x030b);
	CHECK(TOOL(0x060b) == 0);
	TOOL(0x020b);
	CHECK(TOOL(0x060b) == 0xffff);
	fixed_point();
	strings();
	destroy(&m);
	return 0;
}
