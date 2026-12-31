// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// SANE against the 80-bit arithmetic of an x86 processor and the decimal conversions of the C library, which are both exact to the last bit.
#include "iigs_math.h"
#include "tool_call.h"

#include <fenv.h>
#include <float.h>
#include <math.h>

#ifdef __clang__
#pragma STDC FENV_ACCESS ON /* the expected values depend on the rounding of the machine */
#endif

#define PAGE 0x1000u
#define A (DATA + 0x100)
#define B (DATA + 0x200)
#define C (DATA + 0x300)
#define D (DATA + 0x400)
#define HANDLER (DATA + 0x500)
enum { X, DBL, SGL, LNG, INT, CMP };

static struct iigs_cpu after;

/* A call with values of the given sizes pushed in order, then the opword. A size of 0 ends the list. */
static void call_sane(unsigned function, unsigned opword, const uint32_t *values, const uint8_t *sizes)
{
	uint8_t code[64];
	unsigned at = 0;
	for (unsigned i = 0; sizes[i]; ++i)
		for (int part = sizes[i] - 2; part >= 0; part -= 2) {
			code[at++] = 0xf4;
			code[at++] = (uint8_t)(values[i] >> (8 * part));
			code[at++] = (uint8_t)(values[i] >> (8 * part + 8));
		}
	uint8_t tail[] = {0xf4, (uint8_t)opword, (uint8_t)(opword >> 8), 0xa2, 0x0a, (uint8_t)function, 0x22, 0, 0, 0xe1, 0xdb};
	memcpy(code + at, tail, sizeof(tail));
	iigs_guest_write(m.memory, CODE, code, at + sizeof(tail));
	after = (struct iigs_cpu){.memory = m.memory, .s = STACK, .pc = (uint16_t)CODE, .pbr = CODE >> 16, .dbr = 2, .d = 0x1234, .p = IIGS_P_C};
	iigs_dispatch_install(&dispatch, &after);
	bool stopped = iigs_cpu_run(&after, 100000) == IIGS_STOP_STP;
	if (!stopped || after.s != STACK || after.a || after.p & IIGS_P_C || after.d != 0x1234) {
		fprintf(stderr, "%02x0a %04x: stop %d, stack %04x, a %04x, p %02x\n", function, opword, (int)dispatch.result.stop, after.s, after.a, after.p);
		exit(1);
	}
}
#define ADDRESSES(function, opword, ...) call_sane(function, opword, (const uint32_t[]){__VA_ARGS__}, \
	(const uint8_t[sizeof((const uint32_t[]){__VA_ARGS__}) / 4 + 1]){[0 ... sizeof((const uint32_t[]){__VA_ARGS__}) / 4 - 1] = 4})
#define WORD(opword, value) call_sane(9, opword, (const uint32_t[]){value}, (const uint8_t[]){2, 0})

static uint16_t environment(void)
{
	call_sane(9, 0x0003, NULL, (const uint8_t[]){0});
	CHECK((after.y & 0xff) == after.x >> 8);
	return after.x;
}

/* SANE's extended format is not quite the processor's: with an exponent of 0 the significand counts 2^-16383 and not twice that, and the leading
   bit of an infinity means nothing (Apple Numerics Manual, table D-5). */
static void put(uint32_t address, long double value)
{
	uint8_t bytes[10];
	memcpy(bytes, &value, 10);
	if (fpclassify(value) == FP_SUBNORMAL) {
		uint64_t significand;
		memcpy(&significand, bytes, 8);
		significand <<= 1;
		memcpy(bytes, &significand, 8);
	}
	iigs_guest_write(m.memory, address, bytes, 10);
}

static long double get(uint32_t address)
{
	uint64_t significand;
	uint16_t head = (uint16_t)get_word(address + 8);
	iigs_guest_read(m.memory, address, &significand, 8);
	long double value;
	if ((head & 0x7fff) == 0x7fff)
		value = significand << 1 ? NAN : INFINITY;
	else
		value = ldexpl((long double)significand, (head & 0x7fff) - 16383 - 63);
	return head & 0x8000 ? -value : value;
}

/* The smallest numbers have a bit more in SANE's format than the processor can show. */
static bool same(long double x, long double y)
{
	if (isnan(x) || isnan(y))
		return isnan(x) && isnan(y);
	if (!signbit(x) != !signbit(y))
		return false;
	return x == y || (fabsl(y) < 4 * LDBL_MIN && fabsl(x - y) <= LDBL_TRUE_MIN);
}

static uint64_t noise(void)
{
	static uint64_t state = 88172645463325252u;
	state ^= state << 13;
	state ^= state >> 7;
	return state ^= state << 17;
}

/* Numbers near each other and far apart, small whole ones, and the special ones */
static long double number(unsigned i)
{
	static const long double special[] = { 0.0L, -0.0L, 1.0L, -1.0L, INFINITY, -INFINITY, NAN, 0.5L, 3.0L, 32767.5L, -32768.5L, 65535.0L,
		2147483647.5L, 1e4932L, 3.4e-4932L, 1e-4940L, 9223372036854775807.0L, -9223372036854775808.0L };
	if (i < sizeof(special) / sizeof(*special))
		return special[i];
	long double value = 0;
	uint64_t bits = noise() | 1ull << 63;
	uint16_t head = (uint16_t)(noise() & 0x8000);
	head = (uint16_t)(head | (i % 5 == 0 ? noise() % 0x7ffe + 1 : 16383 - 40 + noise() % 80));
	if (i % 7 == 0)
		bits &= 0xffff000000000000u;
	memcpy(&value, &bits, 8);
	memcpy((char *)&value + 8, &head, 2);
	return value;
}

static uint16_t exceptions(void)
{
	int raised = fetestexcept(FE_ALL_EXCEPT);
	return (uint16_t)((raised & FE_INVALID ? 0x100 : 0) | (raised & FE_UNDERFLOW ? 0x200 : 0) | (raised & FE_OVERFLOW ? 0x400 : 0) |
		(raised & FE_DIVBYZERO ? 0x800 : 0) | (raised & FE_INEXACT ? 0x1000 : 0));
}

static const int roundings[4] = { FE_TONEAREST, FE_UPWARD, FE_DOWNWARD, FE_TOWARDZERO };

static void expect(const char *what, uint32_t address, long double x, long double y, long double wanted, uint16_t wanted_flags, unsigned mode)
{
	long double got = get(address);
	uint16_t flags = environment() & 0x1f00;
	/* Just below the processor's smallest normal number SANE still has normal ones. */
	if (fabsl(wanted) < LDBL_MIN && fabsl(wanted) >= LDBL_MIN / 2)
		wanted_flags = (uint16_t)((wanted_flags & ~0x200) | (flags & 0x200));
	if (!same(got, wanted) || flags != wanted_flags) {
		fprintf(stderr, "%s %Lg (%La), %Lg (%La), mode %u: %La, flags %04x, not %La, %04x\n", what, x, x, y, y, mode, got, flags, wanted, wanted_flags);
		exit(1);
	}
}

static void arithmetic(void)
{
	static const char *const names[] = { "add", "subtract", "multiply", "divide" };
	for (unsigned i = 0; i < 6000; ++i) {
		volatile long double x = i < 324 ? number(i / 18) : number(i), y = i < 324 ? number(i % 18) : number(i + 1), wanted;
		unsigned mode = i % 4;
		for (unsigned operation = 0; operation < 4; ++operation) {
			fesetround(roundings[mode]);
			feclearexcept(FE_ALL_EXCEPT);
			switch (operation) {
			case 0: wanted = x + y; break;
			case 1: wanted = x - y; break;
			case 2: wanted = x * y; break;
			default: wanted = x / y; break;
			}
			uint16_t flags = exceptions();
			fesetround(FE_TONEAREST);
			WORD(0x0001, mode << 14);
			put(A, y);
			put(B, x);
			ADDRESSES(9, operation * 2, A, B);
			expect(names[operation], B, x, y, wanted, flags, mode);
		}
		feclearexcept(FE_ALL_EXCEPT);
		fesetround(roundings[mode]);
		wanted = sqrtl(x);
		uint16_t flags = exceptions();
		WORD(0x0001, mode << 14);
		put(B, x);
		ADDRESSES(9, 0x0012, B);
		fesetround(FE_TONEAREST);
		expect("root", B, x, 0, wanted, flags, mode);
	}
}

static void rounding_precision(void)
{
	static const struct { uint16_t word; int bits; } precisions[] = { { 0x0040, 53 }, { 0x0080, 24 } };
	for (unsigned i = 0; i < 2; ++i)
		for (int divisor = 3; divisor < 90; ++divisor) {
			WORD(0x0001, precisions[i].word);
			put(A, divisor);
			put(B, 1);
			ADDRESSES(9, 0x0006, A, B);
			CHECK(same(get(B), i ? (long double)(1.0f / (float)divisor) : (long double)(1.0 / divisor)));
		}
	WORD(0x0001, 0x00c0);
	put(A, 3);
	put(B, 1);
	ADDRESSES(9, 0x0006, A, B);
	CHECK(same(get(B), 1.0L / 3));
	WORD(0x0001, 0);
}

static void operands_in_every_format(void)
{
	for (unsigned i = 0; i < 2000; ++i) {
		long double x = number(i + 20);
		uint64_t bits = noise();
		float single = (float)number(i);
		double real = (double)number(i + 3);
		int64_t comp = (int64_t)(bits >> (i % 60));
		int32_t whole = (int32_t)(bits >> (i % 30));
		int16_t small = (int16_t)(bits >> (i % 14));
		const struct { unsigned format; const void *bytes; unsigned size; long double value; } sources[] = {
			{ DBL, &real, 8, real }, { SGL, &single, 4, single }, { LNG, &whole, 4, whole }, { INT, &small, 2, small }, { CMP, &comp, 8, (long double)comp },
		};
		WORD(0x0001, 0);
		for (unsigned k = 0; k < 5; ++k) {
			iigs_guest_write(m.memory, A, sources[k].bytes, sources[k].size);
			put(B, x);
			ADDRESSES(9, sources[k].format << 8 | 0x04, A, B);
			volatile long double wanted = x * sources[k].value;
			CHECK(same(get(B), wanted));
			ADDRESSES(9, sources[k].format << 8 | 0x0e, A, B);
			CHECK(same(get(B), sources[k].value));
			put(B, x);
			ADDRESSES(9, sources[k].format << 8 | 0x11, A, B);
			CHECK(same(get(B), copysignl(x, sources[k].value)) || isnan(sources[k].value));
		}
	}
}

static void conversions_from_extended(void)
{
	for (unsigned i = 0; i < 4000; ++i) {
		volatile long double x = number(i);
		unsigned mode = i / 18 % 4;
		put(A, x);
		WORD(0x0001, mode << 14);
		uint8_t guard[12];
		memset(guard, 0x5a, sizeof(guard));

		fesetround(roundings[mode]);
		feclearexcept(FE_ALL_EXCEPT);
		volatile double real = (double)x;
		uint16_t flags = exceptions();
		fesetround(FE_TONEAREST);
		iigs_guest_write(m.memory, B, guard, sizeof(guard));
		ADDRESSES(9, 0x0110, A, B);
		double got;
		iigs_guest_read(m.memory, B, &got, 8);
		CHECK((isnan(real) && isnan(got)) || got == real);
		CHECK((environment() & 0x1f00) == flags);
		CHECK(m.memory->ram[B + 8] == 0x5a);

		fesetround(roundings[mode]);
		volatile float single = (float)x;
		long double whole = rintl(x);
		fesetround(FE_TONEAREST);
		ADDRESSES(9, 0x0210, A, B);
		float got_single;
		iigs_guest_read(m.memory, B, &got_single, 4);
		CHECK((isnan(single) && isnan(got_single)) || got_single == single);

		static const struct { unsigned format, size; long double limit; } wholes[] = { { INT, 2, 32768.0L }, { LNG, 4, 2147483648.0L }, { CMP, 8, 9223372036854775808.0L } };
		for (unsigned k = 0; k < 3; ++k) {
			int64_t result = 0;
			WORD(0x0001, mode << 14);
			ADDRESSES(9, wholes[k].format << 8 | 0x10, A, B);
			iigs_guest_read(m.memory, B, &result, wholes[k].size);
			result = (int64_t)((uint64_t)result << (64 - 8 * wholes[k].size)) >> (64 - 8 * wholes[k].size);
			bool fits = whole >= -wholes[k].limit && whole < wholes[k].limit;
			CHECK(result == (fits ? (int64_t)whole : (int64_t)-wholes[k].limit));
			if (!fits)
				CHECK(environment() & 0x100);
		}
		put(B, x);
		ADDRESSES(9, 0x0014, B);
		CHECK(same(get(B), whole));
		put(B, x);
		ADDRESSES(9, 0x0016, B);
		CHECK(same(get(B), truncl(x)));
	}
	WORD(0x0001, 0);
}

static void answers_in_registers(void)
{
	for (unsigned i = 0; i < 1500; ++i) {
		long double x = i < 324 ? number(i / 18) : number(i), y = i < 324 ? number(i % 18) : i % 3 ? number(i + 2) : x;
		put(A, y);
		put(B, x);
		WORD(0x0001, 0);
		ADDRESSES(9, 0x0008 + (i & 2), A, B);
		uint8_t flags = after.p & (IIGS_P_Z | IIGS_P_N | IIGS_P_V);
		/* the relation of the source to the destination */
		uint16_t low = isunordered(x, y) ? 1 : y > x ? 0x40 : y < x ? 0x80 : 2;
		CHECK((after.x & 0xff) == low && (after.y & 0xff) == (low == 2 ? 0 : low) && after.x >> 8 == (after.y & 0xff));
		CHECK(flags == (low == 1 ? 0 : low == 0x40 ? IIGS_P_V : low == 0x80 ? IIGS_P_N : IIGS_P_Z));
		CHECK((environment() & 0x1f00) == (low == 1 && i & 2 ? 0x100 : 0));

		if (isfinite(x) && isfinite(y) && y != 0) {
			int quotient;
			long double rest = remquol(x, y, &quotient);
			ADDRESSES(9, 0x000c, A, B);
			CHECK(same(get(B), rest));
			/* The C library gives three bits of the quotient at least. */
			CHECK((after.x & 7) == (abs(quotient) & 7));
			bool negative = quotient < 0;
			if (quotient & 7)
				CHECK(!!(after.p & IIGS_P_N) == negative && (after.x & 0x8080) == (negative ? 0x8080 : 0) && (after.y & 0xff) == (negative ? 0x80 : 0));
		}
		ADDRESSES(9, 0x001c, A);
		int kind = isnan(y) ? 0xfd : isinf(y) ? 0xfe : y == 0 ? 0xff : fpclassify(y) == FP_SUBNORMAL ? 1 : 0;
		CHECK((after.x & 0xff) == kind && !!(after.p & IIGS_P_N) == !!signbit(y) && (after.y & 0xff) == (signbit(y) ? 0x80 : 0));
	}
	WORDS(A, -5, 0, 0, 0);
	ADDRESSES(9, 0x041c, A);
	CHECK((after.x & 0xff) == 0 && after.y == 0x80);
	WORDS(A, 0, 0);
	ADDRESSES(9, 0x031c, A);
	CHECK((after.x & 0xff) == 0xff && after.y == 0);
	/* a quotient of -128 has no bits left but is negative */
	put(A, -1);
	put(B, 128.25L);
	ADDRESSES(9, 0x000c, A, B);
	CHECK((after.x & 0x7f) == 0 && after.p & IIGS_P_N && get(B) == 0.25L);
}

static void auxiliary(void)
{
	for (unsigned i = 0; i < 1500; ++i) {
		long double x = number(i), y = number(i + 5);
		int by = (int16_t)noise() >> (i % 12);
		put(B, x);
		put(A, y);
		call_sane(9, 0x0018, (const uint32_t[]){(uint16_t)by, B}, (const uint8_t[]){2, 4, 0});
		CHECK(same(get(B), scalbnl(x, by)));
		put(B, x);
		ADDRESSES(9, 0x001a, B);
		CHECK(same(get(B), logbl(x)));
		put(B, x);
		ADDRESSES(9, 0x000d, B);
		CHECK(same(get(B), -x));
		ADDRESSES(9, 0x000f, B);
		CHECK(same(get(B), fabsl(x)));
		put(B, x);
		ADDRESSES(9, 0x001e, A, B);
		CHECK(same(get(B), x == y ? x : nextafterl(x, y)));
		CHECK(same(get(A), y));
		double from = (double)x, to = (double)y, got;
		iigs_guest_write(m.memory, B, &from, 8);
		iigs_guest_write(m.memory, A, &to, 8);
		ADDRESSES(9, 0x011e, A, B);
		iigs_guest_read(m.memory, B, &got, 8);
		CHECK((isnan(got) && (isnan(from) || isnan(to))) || got == nextafter(from, to));
	}
}

static uint32_t record(int negative, int exponent, const char *digits)
{
	WORDS(D, negative, exponent);
	m.memory->ram[D + 4] = (uint8_t)strlen(digits);
	memcpy(m.memory->ram + D + 5, digits, strlen(digits));
	return D;
}

static long double value_of_record(uint32_t address)
{
	char text[64];
	snprintf(text, sizeof(text), "%s%.*se%d", get_word(address) ? "-" : "", m.memory->ram[address + 4], (char *)m.memory->ram + address + 5, get_word(address + 2));
	return strtold(text, NULL);
}

static void decimals(void)
{
	for (unsigned i = 0; i < 2500; ++i) {
		long double x = number(i);
		if (!isfinite(x))
			x = 12.5L;
		int digits = (int)(i % 19) + 1;
		put(A, x);
		/* floating style */
		WORDS(C, 0, digits);
		ADDRESSES(9, 0x000b, C, A, B);
		char text[64];
		snprintf(text, sizeof(text), "%.*Le", digits - 1, fabsl(x));
		CHECK(x == 0 || same(fabsl(value_of_record(B)), fabsl(strtold(text, NULL))));
		CHECK(x == 0 || m.memory->ram[B + 4] == digits);
		CHECK(get_word(B) == !!signbit(x));

		/* the other way, 19 digits */
		uint64_t whole = noise() % 10000000000000000000u;
		int exponent = (int)(noise() % 200) - 100;
		snprintf(text, sizeof(text), "%llue%d", (unsigned long long)whole, exponent);
		long double wanted = strtold(text, NULL);
		*strchr(text, 'e') = 0;
		record(i & 1, exponent, text);
		ADDRESSES(9, 0x0009, D, B);
		CHECK(same(get(B), i & 1 ? -wanted : wanted));
	}
	/* fixed style: digits after the decimal point; the last one's exponent is stored */
	put(A, 1234.5678L);
	WORDS(C, 1, 2);
	ADDRESSES(9, 0x000b, C, A, B);
	CHECK(get_word(B + 2) == -2 && !memcmp(m.memory->ram + B + 4, "\006123457", 7));
	/* too large for the fixed style: digits and an exponent, not a question mark */
	put(A, 1e30L);
	WORDS(C, 1, 2);
	ADDRESSES(9, 0x000b, C, A, B);
	CHECK(value_of_record(B) == 1e30L);
	/* 28 digits are more than the shared code computes with */
	record(0, -20, "1234567890123456789012345678");
	ADDRESSES(9, 0x0009, D, B);
	CHECK(fabsl(get(B) - 12345678.90123456789012345678L) < 1e-9L);
	int whole = -31000;
	WORDS(A, whole);
	WORDS(C, 0, 10);
	ADDRESSES(9, 0x040b, C, A, B);
	CHECK(value_of_record(B) == whole);
}

static uint32_t text_at(uint32_t address, const char *text, bool pascal)
{
	uint8_t length = (uint8_t)strlen(text);
	if (pascal)
		iigs_guest_write(m.memory, address, &length, 1);
	iigs_guest_write(m.memory, address + pascal, text, length + 1u);
	return address;
}

/* The QUIRK of iigs_sane.c: the opwords are 0, 1 and 2, and those of table D-24 (3 and 4) stop the program, see unknown_opwords. The strings and
 * indexes are those of the manual's chapter 17: a Pascal string begins at index 1 after its length, a C string at index 0 and ends with a 0.
 */
static void quirk_scanner_opwords(void)
{
	static const struct { const char *text; int start, end, valid; long double value; } samples[] = {
		{ "12.75", 0, 5, 1, 12.75L }, { "  -3e2 x", 0, 6, 0, -300 }, { "ab7", 2, 3, 1, 7 }, { "1.5e", 0, 3, 1, 1.5L }, { "0.001", 0, 5, 1, 0.001L },
	};
	for (unsigned i = 0; i < 5; ++i)
		for (unsigned opword = 0; opword <= 2; opword += 2) {
			bool pascal = opword == 0;
			WORDS(B, samples[i].start + pascal);
			WORDS(D, 77);
			text_at(A, samples[i].text, pascal);
			ADDRESSES(10, opword, A, B, C, D);
			CHECK(value_of_record(C) == samples[i].value);
			CHECK(get_word(B) == samples[i].end + pascal && get_word(D) == samples[i].valid);
		}
	/* a string without an end stops at the end of the number */
	WORDS(B, 0);
	text_at(A, "42abc", false);
	ADDRESSES(10, 0x5502, A, B, C, D); /* the high byte is ignored */
	CHECK(value_of_record(C) == 42 && get_word(B) == 2);

	record(1, -3, "12345");
	WORDS(C, 1, 2);
	ADDRESSES(10, 1, C, D, A);
	CHECK(!memcmp(m.memory->ram + A, "\006-12.35", 7) || !memcmp(m.memory->ram + A, "\006-12.34", 7) || !memcmp(m.memory->ram + A, "\007-12.345", 8));
	record(0, 2, "15");
	WORDS(C, 0, 3);
	ADDRESSES(10, 1, C, D, A);
	CHECK(!memcmp(m.memory->ram + A + 1, " 1.50e+3", 8));
}

/* With an opword of no table it is not known what is on the stack. */
static void unknown_opwords(void)
{
	static const struct { uint16_t function, opword; } calls[] = { { 9, 0x001f }, { 9, 0x0600 }, { 9, 0x051e }, { 10, 3 }, { 10, 4 }, { 10, 5 }, { 11, 0x22 }, { 11, 1 } };
	for (unsigned i = 0; i < sizeof(calls) / sizeof(*calls); ++i) {
		const uint8_t code[] = { 0xf4, 0, 0, 0xf4, 0, 0, 0xf4, 0, 0, 0xf4, 0, 0, 0xf4, 0, 0, 0xf4, 0, 0, 0xf4, 0, 0, 0xf4, 0, 0,
			0xf4, (uint8_t)calls[i].opword, (uint8_t)(calls[i].opword >> 8), 0xa2, 0x0a, (uint8_t)calls[i].function, 0x22, 0, 0, 0xe1, 0xdb };
		CHECK(iigs_guest_write(m.memory, CODE, code, sizeof(code)));
		after = (struct iigs_cpu){.memory = m.memory, .s = STACK, .pc = (uint16_t)CODE, .pbr = CODE >> 16};
		iigs_dispatch_install(&dispatch, &after);
		CHECK(iigs_cpu_run(&after, 1000) == IIGS_STOP_TRAP && dispatch.result.stop == IIGS_DISPATCH_MISSING);
	}
}

static void elementary(void)
{
	static const struct { unsigned opword; long double (*wanted)(long double); long double from, to; } functions[] = {
		{ 0x00, logl, 0.001L, 1e10L }, { 0x02, log2l, 0.001L, 1e10L }, { 0x04, log1pl, -0.9L, 100 }, { 0x08, expl, -100, 100 },
		{ 0x0a, exp2l, -100, 100 }, { 0x0c, expm1l, -2, 20 }, { 0x18, atanl, -50, 50 }, { 0x1a, sinl, -20, 20 }, { 0x1c, cosl, -20, 20 },
		{ 0x1e, tanl, -1.5L, 1.5L },
	};
	WORD(0x0001, 0);
	for (unsigned k = 0; k < sizeof(functions) / sizeof(*functions); ++k)
		for (unsigned i = 0; i < 300; ++i) {
			long double x = functions[k].from + (functions[k].to - functions[k].from) * (long double)i / 299 + 0.0003L;
			long double wanted = functions[k].wanted(x);
			put(B, x);
			ADDRESSES(11, functions[k].opword, B);
			if (!(fabsl(get(B) - wanted) <= fabsl(wanted) * 1e-18L + 1e-19L)) {
				fprintf(stderr, "function %02x of %Lg: %.20Lg, not %.20Lg\n", functions[k].opword, x, get(B), wanted);
				exit(1);
			}
		}
	put(B, 1.5L);
	call_sane(11, 0x10, (const uint32_t[]){(uint16_t)-3, B}, (const uint8_t[]){2, 4, 0});
	CHECK(fabsl(get(B) - 8.0L / 27) < 1e-19L);
	put(A, 0.5L);
	put(B, 2);
	ADDRESSES(11, 0x12, A, B);
	CHECK(fabsl(get(B) - sqrtl(2)) < 2e-19L);
	/* rate, periods, result */
	put(A, 0.1L);
	put(B, 2);
	ADDRESSES(11, 0x14, A, B, C);
	CHECK(fabsl(get(C) - 1.21L) < 1e-18L);
	ADDRESSES(11, 0x16, A, B, C);
	CHECK(fabsl(get(C) - (1 / 1.1L + 1 / 1.21L)) < 1e-18L);
	/* 7^5 * x mod 2^31 - 1 */
	put(B, 1);
	for (unsigned i = 0; i < 3; ++i)
		ADDRESSES(11, 0x20, B);
	CHECK(get(B) == 1622650073.0L);
	put(B, -1);
	ADDRESSES(11, 0x00, B);
	CHECK(isnan(get(B)) && environment() & 0x100);
}

static void environment_and_halts(void)
{
	WORD(0x0001, 0xd20d);
	CHECK(environment() == 0xd20d);
	CHECK((unsigned)get_word(PAGE + 28) == 0xffffd20du);
	WORD(0x001b, 0x02);
	CHECK(!(after.p & IIGS_P_Z));
	WORD(0x001b, 0x05);
	CHECK(after.p & IIGS_P_Z);
	ADDRESSES(9, 0x0017, C);
	CHECK((uint16_t)get_word(C) == 0xd20d && environment() == 0);
	WORD(0x0015, 0x10);
	CHECK(environment() == 0x1000);
	WORD(0x0019, 0x4200);
	CHECK(environment() == 0x5200);

	ADDRESSES(9, 0x0005, 0x00123456);
	call_sane(9, 0x0007, NULL, (const uint8_t[]){0});
	CHECK(after.x == 0x3456 && (after.y & 0xff) == 0x34 && after.y == 0x1234);

	/* The handler counts, keeps what it got and returns the pending exceptions: INC count; STA got; LDA 30; RTL */
	static const uint8_t handler[] = { 0x8d, 0x02, 0x18, 0xee, 0x00, 0x18, 0xa5, 0x1e, 0x6b };
	iigs_guest_write(m.memory, HANDLER, handler, sizeof(handler));
	WORDS(0x021800, 0, 0);
	ADDRESSES(9, 0x0005, HANDLER);
	WORD(0x0001, 0x0008); /* halt on a division by zero */
	put(A, 0);
	put(B, 1);
	ADDRESSES(9, 0x0006, A, B);
	CHECK(isinf(get(B)));
	CHECK(get_word(0x021800) == 1 && get_word(0x021802) == 8);
	CHECK(get_word(PAGE + 10) == 6 && iigs_read(m.memory->ram + PAGE + 12, 4) == B && iigs_read(m.memory->ram + PAGE + 16, 4) == A);
	CHECK(get_word(PAGE + 6) == 0x1234);
	CHECK(environment() == 0x0808);
	/* no halt for an exception that is not enabled */
	put(A, 3);
	put(B, 1);
	ADDRESSES(9, 0x0006, A, B);
	CHECK(get_word(0x021800) == 1 && environment() == 0x1808);
	/* the direct page of a conversion to a decimal record, and of an elementary function */
	WORD(0x0001, 0x0010);
	put(A, 1.0L / 3);
	WORDS(C, 0, 3);
	ADDRESSES(9, 0x000b, C, A, B);
	CHECK(get_word(0x021800) == 2 && get_word(PAGE + 10) == 0x0b && iigs_read(m.memory->ram + PAGE + 12, 4) == C);
	CHECK(iigs_read(m.memory->ram + PAGE + 16, 4) == A && iigs_read(m.memory->ram + PAGE + 20, 4) == B);
	put(B, 2);
	ADDRESSES(11, 0x00, B);
	CHECK(get_word(0x021800) == 3 && get_word(PAGE + 10) == 0x19);
	/* a comparison that halts still answers */
	WORD(0x0001, 0x0001);
	put(A, NAN);
	ADDRESSES(9, 0x000a, A, B);
	CHECK(get_word(0x021800) == 4 && m.memory->ram[PAGE + 32] == 1 && m.memory->ram[PAGE + 33] == 1);
	CHECK((after.x & 0xff) == 1 && environment() == 0x0101);
	ADDRESSES(9, 0x0005, 0);
	WORD(0x0001, 0);
}

/* Operands outside the memory and across its end: nothing is changed, and the call still removes its parameters. */
static void bad_addresses(void)
{
	static const uint32_t addresses[] = { 0x00fffffa, 0x01000000, 0xffffffff, 0x00000000 };
	static const uint8_t operands[0x20] = { 2, 0, 2, 0, 2, 0, 2, 0, 2, 2, 2, 3, 2, 1, 2, 1, 2, 2, 1, 0, 1, 0, 1, 1, 0, 0, 1, 0, 1, 0, 2, 0 };
	WORD(0x0001, 0);
	for (unsigned i = 0; i < 4; ++i)
		for (unsigned operation = 0; operation < 0x20; ++operation)
			for (unsigned format = 0; format < 6; ++format) {
				const uint32_t values[3] = { addresses[i], addresses[i], addresses[i] };
				uint8_t sizes[4] = {0};
				memset(sizes, 4, operands[operation]);
				/* Tables D-11 and D-12 have the operations on one number for one format, and Nextafter for three. */
				unsigned formats = operation == 0x1e ? 3 : operands[operation] == 1 && operation != 0x1c && operation != 0x17 ? 1 : 6;
				if (operands[operation] && format < formats)
					call_sane(9, format << 8 | operation, values, sizes);
			}
	for (unsigned i = 0; i < 4; ++i) {
		ADDRESSES(10, 0, addresses[i], addresses[i], addresses[i], addresses[i]);
		ADDRESSES(10, 2, addresses[i], addresses[i], addresses[i], addresses[i]);
		ADDRESSES(10, 1, addresses[i], addresses[i], addresses[i]);
		ADDRESSES(11, 0x1a, addresses[i]);
	}
}

static void housekeeping(void)
{
	CHECK(TOOL(0x060a) == 0);
	CHECK(TOOL(0x020a, PAGE) == 0 && !tool_error);
	CHECK(TOOL(0x060a) == 0xffff);
	CHECK(TOOL(0x040a) == 0x0300);
	CHECK(environment() == 0);
}

int main(void)
{
	static struct iigs_sane sane;
	start_machine();
	CHECK(iigs_sane_register(&sane, &dispatch));
	check_rows(0x0a, 9);
	housekeeping();
	arithmetic();
	rounding_precision();
	operands_in_every_format();
	conversions_from_extended();
	answers_in_registers();
	auxiliary();
	decimals();
	quirk_scanner_opwords();
	elementary();
	environment_and_halts();
	bad_addresses();
	unknown_opwords();
	destroy(&m);
	return 0;
}
