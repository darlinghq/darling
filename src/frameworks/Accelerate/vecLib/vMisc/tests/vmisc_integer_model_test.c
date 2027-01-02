/*
 This file is part of Darling.

 Copyright (C) 2027 Lubos Dolezel

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

#include <libvMisc/vForce.h>

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { max_bytes = 128, cases = 1024 };
typedef struct { uint8_t bytes[max_bytes]; } Number;
enum Operation { ADD, SUB, ADD_S, SUB_S, NEG, MULT, DIV, MOD, LL, LR, AR, ROL, ROR };

static unsigned trial;
static uint32_t state = 0x7f548d23;

static uint32_t random_bits(void)
{
	state ^= state << 13;
	state ^= state >> 17;
	return state ^= state << 5;
}

static void check(int predicate, const char *name)
{
	if (!predicate)
	{
		fprintf(stderr, "%s case %u\n", name, trial);
		exit(1);
	}
}

static void native_words(void *dst, const Number *value, unsigned size)
{
	uint8_t *raw = dst;
	if (size == 1)
		raw[0] = value->bytes[0];
	else if (size == 2)
	{
		uint16_t n = value->bytes[0] + 256u * value->bytes[1];
		memcpy(raw, &n, sizeof(n));
	}
	else
	{
		for (unsigned i = 0; i < size; i += 4)
		{
			const uint32_t n = value->bytes[i] | (uint32_t)value->bytes[i+1] << 8 |
				(uint32_t)value->bytes[i+2] << 16 | (uint32_t)value->bytes[i+3] << 24;
			const uint16_t endian = 1;
			const unsigned position = *(const uint8_t *)&endian ? i : size - 4 - i;
			memcpy(raw + position, &n, sizeof(n));
		}
	}
}

static void check_number(const void *actual, const Number *expected, unsigned n, const char *name)
{
	uint8_t raw[max_bytes];
	native_words(raw, expected, n);
	check(memcmp(raw, actual, n) == 0, name);
}

static Number operand(unsigned bytes, unsigned variant)
{
	Number n = {{0}};
	for (unsigned i = 0; i < bytes; ++i)
		n.bytes[i] = (uint8_t)random_bits();
	switch (trial)
	{
		case 0: memset(n.bytes, 0, bytes); break;
		case 1: memset(n.bytes, variant ? 0 : 255, bytes); break;
		case 2: memset(n.bytes, 0, bytes); n.bytes[bytes - 1] = variant ? 0 : 128; break;
		case 3: memset(n.bytes, variant ? 255 : 0, bytes); if (!variant) n.bytes[bytes - 1] = 128; break;
		case 4: memset(n.bytes, 255, bytes); if (!variant) n.bytes[bytes - 1] = 127; break;
		case 5: memset(n.bytes, 0, bytes); n.bytes[0] = variant ? 1 : 0; break;
		default:
			if (variant && trial % 7 == 0 && bytes > 2)
				memset(n.bytes + bytes / 2, 0, bytes - bytes / 2);
			break;
	}
	return n;
}

static int sign_of(Number x, unsigned size)
{
	return x.bytes[size - 1] >= 128;
}

static Number negated(Number x, unsigned n)
{
	unsigned i = 0;
	while (i < n && x.bytes[i] == 0)
		++i;
	if (i < n)
	{
		x.bytes[i] = (uint8_t)(256 - x.bytes[i]);
		++i;
	}
	for (; i < n; ++i)
		x.bytes[i] = (uint8_t)(255 - x.bytes[i]);
	return x;
}

static Number bounded(unsigned n, int is_signed, int low)
{
	Number z = {{0}};
	if (low)
		z.bytes[n - 1] = is_signed ? 128 : 0;
	else
	{
		memset(z.bytes, 255, n);
		z.bytes[n - 1] = is_signed ? 127 : 255;
	}
	return z;
}

static Number addition(Number a, Number b, unsigned n, int op, int is_signed)
{
	const int subtract = op == SUB || op == SUB_S;
	const int saturate = op == ADD_S || op == SUB_S;
	Number result = {{0}};
	int carry = 0;
	for (unsigned i = 0; i < n; ++i)
	{
		const int sum = (int)a.bytes[i] + (subtract ? -(int)b.bytes[i] : b.bytes[i]) + carry;
		result.bytes[i] = (uint8_t)(sum + 256);
		carry = (sum + 256) / 256 - 1;
	}
	if (saturate && !is_signed && carry)
		return bounded(n, 0, carry < 0);
	if (saturate && is_signed &&
		sign_of(result, n) != sign_of(a, n) && (sign_of(a, n) != sign_of(b, n)) == subtract)
		return bounded(n, 1, sign_of(a, n));
	return result;
}

static Number product(Number a, Number b, unsigned n, unsigned out, int is_signed)
{
	const int sa = is_signed && sign_of(a, n);
	const int sb = is_signed && sign_of(b, n);
	if (sa) a = negated(a, n);
	if (sb) b = negated(b, n);
	Number z = {{0}};
	unsigned carry = 0;
	for (unsigned k = 0; k < out; ++k)
	{
		for (unsigned j = 0; j < n && j <= k; ++j)
			if (k - j < n)
				carry += (unsigned)a.bytes[j] * b.bytes[k - j];
		z.bytes[k] = (uint8_t)(carry % 256);
		carry /= 256;
	}
	return sa != sb ? negated(z, out) : z;
}

static int bit(Number n, unsigned index)
{
	return (n.bytes[index / 8] >> (index % 8)) & 1;
}

static int significant_bits(Number a, unsigned n)
{
	for (int i = (int)n * 8; i > 0; --i)
		if (bit(a, (unsigned)i - 1))
			return i;
	return 0;
}

static Number shifted(Number a, unsigned n, unsigned count, int op)
{
	Number z = {{0}};
	const int width = (int)n * 8, k = (int)(count % (unsigned)width);
	for (int i = 0; i < width; ++i)
	{
		int source = (op == LL || op == ROL) ? i - k : i + k;
		if (op == ROL || op == ROR)
			source = (source + width) % width;
		const int value = source >= 0 && source < width ? bit(a, (unsigned)source) :
			(op == AR && bit(a, (unsigned)width - 1));
		z.bytes[i/8] |= (uint8_t)(value << (i % 8));
	}
	return z;
}

static int compare(Number a, Number b, unsigned n)
{
	while (n > 0)
	{
		--n;
		const int diff = (int)a.bytes[n] - b.bytes[n];
		if (diff)
			return diff;
	}
	return 0;
}

static Number division(Number a, Number b, unsigned n, int is_signed, Number *remainder)
{
	const int sa = is_signed && sign_of(a, n), sb = is_signed && sign_of(b, n);
	Number quotient = {{0}};
	if (significant_bits(b, n) == 0)
	{
		*remainder = a;
		return bounded(n, is_signed, sa);
	}
	if (sa) a = negated(a, n);
	if (sb) b = negated(b, n);
	for (int i = significant_bits(a, n) - significant_bits(b, n); i >= 0; --i)
	{
		const Number candidate = shifted(b, n, (unsigned)i, LL);
		if (compare(a, candidate, n) >= 0)
		{
			a = addition(a, candidate, n, SUB, 0);
			quotient.bytes[i/8] |= (uint8_t)(1u << (i % 8));
		}
	}
	*remainder = sa ? negated(a, n) : a;
	return sa != sb ? negated(quotient, n) : quotient;
}

static unsigned shift_count(unsigned width)
{
	const unsigned edge[] = {0, 7, 8, width - 1, width, width + 1, width * 2 + 5};
	return trial < sizeof(edge)/sizeof(edge[0]) ? edge[trial] : random_bits() % (width * 3);
}

#define CHECK_INT(value, expected, bytes, name) check_number(&(value), &(expected), bytes, #name)
#define CHECK_WIDE_OP(name, op) \
	name(&x, &y, &z); expect = addition(a, b, bytes, op, is_signed); \
	CHECK_INT(z, expect, bytes, name)

#define WIDE_ARITHMETIC(prefix, width, signedness) \
	static void test_##prefix##width(void) \
	{ \
		enum { bytes = width / 8, is_signed = signedness }; \
		const Number a = operand(bytes, 0), b = operand(bytes, 1); \
		prefix##width x, y, z, r; \
		native_words(&x, &a, bytes); native_words(&y, &b, bytes); \
		Number expect; \
		CHECK_WIDE_OP(prefix##width##Add, ADD); \
		CHECK_WIDE_OP(prefix##width##Sub, SUB); \
		CHECK_WIDE_OP(prefix##width##AddS, ADD_S); \
		CHECK_WIDE_OP(prefix##width##SubS, SUB_S); \
		expect = negated(a, bytes); prefix##width##Neg(&x, &z); \
		CHECK_INT(z, expect, bytes, prefix##width##Neg); \
		expect = product(a, b, bytes, bytes, is_signed); \
		prefix##width##HalfMultiply(&x, &y, &z); \
		CHECK_INT(z, expect, bytes, prefix##width##HalfMultiply); \
		Number rem; expect = division(a, b, bytes, is_signed, &rem); \
		prefix##width##Divide(&x, &y, &z, &r); \
		CHECK_INT(z, expect, bytes, prefix##width##Divide); \
		CHECK_INT(r, rem, bytes, prefix##width##Divide.remainder); \
		prefix##width##Mod(&x, &y, &r); \
		CHECK_INT(r, rem, bytes, prefix##width##Mod); \
		if (trial == 0) \
		{ \
			prefix##width##Divide(&x, &y, &x, NULL); \
			CHECK_INT(x, expect, bytes, prefix##width##Divide.alias); \
		} \
	}

WIDE_ARITHMETIC(vU, 256, 0)
WIDE_ARITHMETIC(vU, 512, 0)
WIDE_ARITHMETIC(vU, 1024, 0)
WIDE_ARITHMETIC(vS, 256, 1)
WIDE_ARITHMETIC(vS, 512, 1)
WIDE_ARITHMETIC(vS, 1024, 1)

#define FULL_MULTIPLY(prefix, width, twice, is_signed) \
	static void test_##prefix##width##FullMultiply(void) \
	{ \
		enum { bytes = width / 8 }; \
		const Number a = operand(bytes, 0), b = operand(bytes, 1); \
		prefix##width x, y; prefix##twice z; \
		native_words(&x, &a, bytes); native_words(&y, &b, bytes); \
		prefix##width##FullMultiply(&x, &y, &z); \
		const Number expect = product(a, b, bytes, bytes * 2, is_signed); \
		CHECK_INT(z, expect, 2 * bytes, prefix##width##FullMultiply); \
	}

FULL_MULTIPLY(vU, 128, 256, 0)
FULL_MULTIPLY(vU, 256, 512, 0)
FULL_MULTIPLY(vU, 512, 1024, 0)
FULL_MULTIPLY(vS, 128, 256, 1)
FULL_MULTIPLY(vS, 256, 512, 1)
FULL_MULTIPLY(vS, 512, 1024, 1)

#define WIDE_SHIFT(name, op, type, width) \
	do { \
		type x, z; native_words(&x, &a, width / 8); name(&x, count, &z); \
		const Number result = shifted(a, width / 8, count, op); \
		CHECK_INT(z, result, width / 8, name); \
	} while (0)
#define WIDE_SHIFTS(width) \
	static void test_shifts_##width(void) \
	{ \
		const Number a = operand(width / 8, 0); const unsigned count = shift_count(width); \
		WIDE_SHIFT(vLL##width##Shift, LL, vU##width, width); \
		WIDE_SHIFT(vLR##width##Shift, LR, vU##width, width); \
		WIDE_SHIFT(vA##width##Shift, AR, vS##width, width); \
		WIDE_SHIFT(vL##width##Rotate, ROL, vU##width, width); \
		WIDE_SHIFT(vR##width##Rotate, ROR, vU##width, width); \
	}
WIDE_SHIFTS(256)
WIDE_SHIFTS(512)
WIDE_SHIFTS(1024)

#define CHECK_LANES(name, call, expected) \
	do { \
		__typeof__(call) value = call; \
		for (unsigned index = 0; index < lanes; ++index) \
		{ \
			const Number result = (expected); \
			check_number((const char *)&value + index * bytes, &result, bytes, #name); \
		} \
	} while (0)
#define LANE_MUL_DIV(prefix, width, type, is_signed) \
	static void test_##prefix##width##muldiv(void) \
	{ \
		enum { bytes = width / 8, lanes = 16 / bytes }; \
		Number a[lanes], b[lanes], expected[lanes], remainders[lanes]; \
		type x, y, r; \
		for (unsigned i = 0; i < lanes; ++i) \
		{ \
			a[i] = operand(bytes, 0); b[i] = operand(bytes, 1); \
			native_words((char *)&x + i*bytes, a+i, bytes); \
			native_words((char *)&y + i*bytes, b+i, bytes); \
			expected[i] = product(a[i], b[i], bytes, bytes, is_signed); \
		} \
		CHECK_LANES(prefix##width##HalfMultiply, prefix##width##HalfMultiply(x,y), expected[index]); \
		for (unsigned i = 0; i < lanes; ++i) \
			expected[i] = division(a[i], b[i], bytes, is_signed, remainders+i); \
		CHECK_LANES(prefix##width##Divide, prefix##width##Divide(x,y,&r), expected[index]); \
		CHECK_LANES(prefix##width##Divide.remainder, r, remainders[index]); \
	}

LANE_MUL_DIV(vU, 8, vUInt8, 0)
LANE_MUL_DIV(vU, 16, vUInt16, 0)
LANE_MUL_DIV(vU, 32, vUInt32, 0)
LANE_MUL_DIV(vU, 64, vUInt32, 0)
LANE_MUL_DIV(vU, 128, vUInt32, 0)
LANE_MUL_DIV(vS, 8, vSInt8, 1)
LANE_MUL_DIV(vS, 16, vSInt16, 1)
LANE_MUL_DIV(vS, 32, vSInt32, 1)
LANE_MUL_DIV(vS, 64, vSInt32, 1)
LANE_MUL_DIV(vS, 128, vSInt32, 1)

#define ADD_CASE(name, call, op) \
	do { \
		for (unsigned i = 0; i < lanes; ++i) \
			expected[i] = addition(a[i], b[i], bytes, op, is_signed); \
		CHECK_LANES(name, call, expected[index]); \
	} while (0)
#define VECTOR_ADDS(prefix, width, type, ops_type, signedness) \
	static void test_##prefix##width##addsub(void) \
	{ \
		enum { bytes = width / 8, lanes = 16 / bytes, is_signed = signedness }; \
		Number a[lanes], b[lanes], expected[lanes]; \
		type x, y; \
		for (unsigned i = 0; i < lanes; ++i) \
		{ \
			a[i] = operand(bytes, 0); b[i] = operand(bytes, 1); \
			native_words((char *)&x + i*bytes, a+i, bytes); \
			native_words((char *)&y + i*bytes, b+i, bytes); \
		} \
		ADD_CASE(prefix##width##Add, prefix##width##Add(x,y), ADD); \
		ADD_CASE(prefix##width##Sub, prefix##width##Sub((ops_type)x,(ops_type)y), SUB); \
		ADD_CASE(prefix##width##AddS, prefix##width##AddS(x,y), ADD_S); \
		ADD_CASE(prefix##width##SubS, prefix##width##SubS(x,y), SUB_S); \
		CHECK_LANES(prefix##width##Neg, prefix##width##Neg(x), negated(a[index],bytes)); \
	}

VECTOR_ADDS(vU, 64, vUInt32, vUInt32, 0)
VECTOR_ADDS(vU, 128, vUInt32, vUInt32, 0)
VECTOR_ADDS(vS, 64, vSInt32, vUInt32, 1)
VECTOR_ADDS(vS, 128, vSInt32, vSInt32, 1)

#define FULL_LANES(prefix, width, type, is_signed) \
	static void test_##prefix##width##full(void) \
	{ \
		enum { bytes = width / 8, lanes = 16 / bytes }; \
		Number a[lanes], b[lanes]; \
		type x, y; \
		for (unsigned i = 0; i < lanes; ++i) \
		{ \
			a[i] = operand(bytes, 0); b[i] = operand(bytes, 1); \
			native_words((char *)&x + i*bytes, a+i, bytes); \
			native_words((char *)&y + i*bytes, b+i, bytes); \
		} \
		type even = prefix##width##FullMulEven(x,y), odd = prefix##width##FullMulOdd(x,y); \
		const uint16_t endian = 1; \
		const unsigned high = *(const uint8_t *)&endian; \
		for (unsigned i = 0; i < lanes; i += 2) \
		{ \
			const Number e = product(a[i+high], b[i+high], bytes, 2*bytes, is_signed); \
			const Number o = product(a[i+!high], b[i+!high], bytes, 2*bytes, is_signed); \
			check_number((const char *)&even + i*bytes, &e, 2*bytes, #prefix #width "FullMulEven"); \
			check_number((const char *)&odd + i*bytes, &o, 2*bytes, #prefix #width "FullMulOdd"); \
		} \
	}
FULL_LANES(vU, 32, vUInt32, 0)
FULL_LANES(vU, 64, vUInt32, 0)
FULL_LANES(vS, 32, vSInt32, 1)
FULL_LANES(vS, 64, vSInt32, 1)

static void check_vector_shift(vUInt32 actual, const Number *a, unsigned count,
	unsigned second, unsigned bytes, int op, const char *name)
{
	const Number first = shifted(a[0], bytes, count, op);
	check_number(&actual, &first, bytes, name);
	if (bytes == 8)
	{
		const Number next = shifted(a[1], bytes, second, op);
		check_number((const char *)&actual + bytes, &next, bytes, name);
	}
}

#define SHIFT_CASE(prefix, op, name) \
	check_vector_shift(prefix##64##name(pair, factors), a, count, count, 8, op, #prefix "64" #name); \
	check_vector_shift(prefix##64##name##2(pair, factors), a, physical_first, physical_second, 8, op, #prefix "64" #name "2"); \
	check_vector_shift(prefix##128##name(full, factors), &b, count, 0, 16, op, #prefix "128" #name)

static void test_vector_shifts(void)
{
	Number a[2] = {operand(8, 0), operand(8, 1)};
	const Number b = operand(16, 0);
	vUInt32 pair, full;
	native_words(&pair, a, 8);
	native_words((char *)&pair + 8, a+1, 8);
	native_words(&full, &b, 16);
	const uint16_t endian = 1;
	const unsigned low = *(const uint8_t *)&endian ? 0 : 15;
	const unsigned other = *(const uint8_t *)&endian ? 8 : 7;
	const unsigned count = (uint8_t)shift_count(128), second = (uint8_t)random_bits();
	vUInt8 factors = {0};
	for (unsigned i = 0; i < 16; ++i)
		factors[i] = (uint8_t)random_bits();
	factors[low] = (uint8_t)count;
	factors[other] = (uint8_t)second;
	const unsigned physical_first = low == 0 ? count : second;
	const unsigned physical_second = low == 0 ? second : count;
	SHIFT_CASE(vLL, LL, Shift);
	SHIFT_CASE(vLR, LR, Shift);
	SHIFT_CASE(vA, AR, Shift);
	SHIFT_CASE(vL, ROL, Rotate);
	SHIFT_CASE(vR, ROR, Rotate);
}

static void test_quirk_shift_counts_wrap(void)
{
	vU256 a = {0}, z;
	a.s.LSW = 13;
	vLL256Shift(&a, 256, &z);
	check(z.s.LSW == 13 && z.s.MSW == 0, "wide shift by its width");
}

static void test_quirk_zero_lane_divisor(void)
{
	const vSInt32 a = {42, -42, INT32_MIN, 0}, b = {0, 0, -1, 0};
	vSInt32 r;
	const vSInt32 q = vS32Divide(a, b, &r);
	check(q[0] == INT32_MAX && r[0] == 42 && q[2] == INT32_MIN && r[2] == 0,
		"zero divisor and minimum divided by minus one");
}

#define CHECK_LAYOUT(type, width) \
	do { \
		type value = {0}; \
		Number expect = {{0}}; \
		value.s.MSW = 0x11223344; value.s.d2 = 0x55667788; value.s.LSW = 0x99aabbcc; \
		expect.bytes[width/8-1] = 0x11; expect.bytes[width/8-2] = 0x22; \
		expect.bytes[width/8-3] = 0x33; expect.bytes[width/8-4] = 0x44; \
		expect.bytes[width/8-5] = 0x55; expect.bytes[width/8-6] = 0x66; \
		expect.bytes[width/8-7] = 0x77; expect.bytes[width/8-8] = 0x88; \
		expect.bytes[3] = 0x99; expect.bytes[2] = 0xaa; expect.bytes[1] = 0xbb; expect.bytes[0] = 0xcc; \
		check(sizeof(value) == width/8 && _Alignof(type) == 16, #type " size and alignment"); \
		check_number(&value, &expect, width/8, #type " significance order"); \
	} while (0)

static void test_layout(void)
{
	CHECK_LAYOUT(vU128, 128); CHECK_LAYOUT(vS128, 128);
	CHECK_LAYOUT(vU256, 256); CHECK_LAYOUT(vS256, 256);
	CHECK_LAYOUT(vU512, 512); CHECK_LAYOUT(vS512, 512);
	CHECK_LAYOUT(vU1024, 1024); CHECK_LAYOUT(vS1024, 1024);
}

int main(void)
{
	test_layout();
	test_quirk_shift_counts_wrap();
	test_quirk_zero_lane_divisor();
	for (trial = 0; trial < cases + 6; ++trial)
	{
		test_vU256(); test_vU512(); test_vU1024();
		test_vS256(); test_vS512(); test_vS1024();
		test_vU128FullMultiply(); test_vU256FullMultiply(); test_vU512FullMultiply();
		test_vS128FullMultiply(); test_vS256FullMultiply(); test_vS512FullMultiply();
		test_shifts_256(); test_shifts_512(); test_shifts_1024(); test_vector_shifts();
		test_vU8muldiv(); test_vU16muldiv(); test_vU32muldiv(); test_vU64muldiv(); test_vU128muldiv();
		test_vS8muldiv(); test_vS16muldiv(); test_vS32muldiv(); test_vS64muldiv(); test_vS128muldiv();
		test_vU64addsub(); test_vU128addsub(); test_vS64addsub(); test_vS128addsub();
		test_vU32full(); test_vU64full(); test_vS32full(); test_vS64full();
	}
	puts("integer model: OK");
	return 0;
}
