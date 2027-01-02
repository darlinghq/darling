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

#include <stdbool.h>
#include <stddef.h>
#include <string.h>

enum { max_words = 32 };

/* The named MSW/LSW fields in the vecLib reference define the PowerPC order.
 * The arm64 SDK places LSW first, observed on macOS 27.3. Use numerical
 * low-word-first order inside the arithmetic regardless of native layout.
 */
static void import_words(uint32_t *words, const void *input, size_t count)
{
	memcpy(words, input, count * sizeof(*words));
#if __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
	for (size_t i = 0; i < count / 2; ++i)
	{
		const uint32_t low = words[i];
		words[i] = words[count - 1 - i];
		words[count - 1 - i] = low;
	}
#endif
}

static void export_words(void *output, const uint32_t *words, size_t count)
{
#if __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
	uint32_t ordered[max_words];
	for (size_t i = 0; i < count; ++i)
		ordered[i] = words[count - 1 - i];
	memcpy(output, ordered, count * sizeof(*words));
#else
	memcpy(output, words, count * sizeof(*words));
#endif
}

static uint32_t add_words(uint32_t *z, const uint32_t *a, const uint32_t *b, size_t n)
{
	uint64_t carry = 0;
	for (size_t i = 0; i < n; ++i)
	{
		carry += (uint64_t)a[i] + b[i];
		z[i] = (uint32_t)carry;
		carry >>= 32;
	}
	return (uint32_t)carry;
}

static uint32_t sub_words(uint32_t *z, const uint32_t *a, const uint32_t *b, size_t n)
{
	uint64_t borrow = 0;
	for (size_t i = 0; i < n; ++i)
	{
		const uint64_t diff = (uint64_t)a[i] - b[i] - borrow;
		z[i] = (uint32_t)diff;
		borrow = diff >> 63;
	}
	return (uint32_t)borrow;
}

static void negate_words(uint32_t *z, const uint32_t *a, size_t n)
{
	uint64_t carry = 1;
	for (size_t i = 0; i < n; ++i)
	{
		carry += (uint32_t)~a[i];
		z[i] = (uint32_t)carry;
		carry >>= 32;
	}
}

static void limit_words(uint32_t *z, size_t n, bool is_signed, bool negative)
{
	if (negative)
	{
		memset(z, 0, n * sizeof(*z));
		if (is_signed)
			z[n - 1] = UINT32_C(0x80000000);
	}
	else
	{
		memset(z, 0xff, n * sizeof(*z));
		if (is_signed)
			z[n - 1] >>= 1;
	}
}

static void add_or_sub(void *out, const void *x, const void *y, size_t n,
	bool subtract, bool saturate, bool is_signed)
{
	uint32_t a[max_words], b[max_words], z[max_words];
	import_words(a, x, n);
	import_words(b, y, n);
	const uint32_t carry = subtract ? sub_words(z, a, b, n) : add_words(z, a, b, n);
	if (saturate)
	{
		const uint32_t sa = a[n - 1] >> 31, sb = b[n - 1] >> 31, sz = z[n - 1] >> 31;
		const bool overflow = is_signed ? ((sa ^ sb) == subtract && sz != sa) : carry != 0;
		if (overflow)
			limit_words(z, n, is_signed, is_signed ? sa != 0 : subtract);
	}
	export_words(out, z, n);
}

static void negate(void *out, const void *x, size_t n)
{
	uint32_t a[max_words];
	import_words(a, x, n);
	negate_words(a, a, n);
	export_words(out, a, n);
}

static void multiply(void *out, const void *x, const void *y, size_t n,
	bool full, bool is_signed)
{
	uint32_t a[max_words], b[max_words], z[max_words] = {0};
	import_words(a, x, n);
	import_words(b, y, n);
	for (size_t i = 0; i < n; ++i)
	{
		const size_t columns = full ? n : n - i;
		uint64_t carry = 0;
		for (size_t j = 0; j < columns; ++j)
		{
			carry += (uint64_t)a[i] * b[j] + z[i + j];
			z[i + j] = (uint32_t)carry;
			carry >>= 32;
		}
		if (full)
			z[i + n] = (uint32_t)carry;
	}
	/* Sign extension of a negative operand subtracts the other operand
	 * from the high half. The low half is the same modulo 2^width.
	 */
	if (full && is_signed)
	{
		if (a[n - 1] >> 31)
			sub_words(z + n, z + n, b, n);
		if (b[n - 1] >> 31)
			sub_words(z + n, z + n, a, n);
	}
	export_words(out, z, full ? 2 * n : n);
}

static int compare_words(const uint32_t *a, const uint32_t *b, size_t n)
{
	while (n > 0)
	{
		--n;
		if (a[n] != b[n])
			return a[n] > b[n] ? 1 : -1;
	}
	return 0;
}

static void divide_words(uint32_t *q, uint32_t *r, const uint32_t *a,
	const uint32_t *b, size_t n)
{
	for (size_t bit = 32 * n; bit > 0;)
	{
		--bit;
		uint32_t carry = (a[bit / 32] >> (bit % 32)) & 1;
		for (size_t j = 0; j < n; ++j)
		{
			const uint32_t upper = r[j] >> 31;
			r[j] = (r[j] << 1) | carry;
			carry = upper;
		}
		if (carry || compare_words(r, b, n) >= 0)
		{
			sub_words(r, r, b, n);
			q[bit / 32] |= UINT32_C(1) << (bit % 32);
		}
	}
}

static void divide(void *quotient, void *remainder, const void *x, const void *y,
	size_t n, bool is_signed)
{
	uint32_t a[max_words], b[max_words], q[max_words] = {0}, r[max_words] = {0};
	import_words(a, x, n);
	import_words(b, y, n);
	const bool negative_a = is_signed && (a[n - 1] >> 31);
	const bool negative_b = is_signed && (b[n - 1] >> 31);
	if (compare_words(b, r, n) == 0)
	{
		/* GUESS: for wide division outside its domain, use the defined
		 * lane convention of a saturated quotient and the original dividend.
		 */
		limit_words(q, n, is_signed, negative_a);
		memcpy(r, a, n * sizeof(*r));
	}
	else
	{
		if (negative_a)
			negate_words(a, a, n);
		if (negative_b)
			negate_words(b, b, n);
		divide_words(q, r, a, b, n);
		if (negative_a != negative_b)
			negate_words(q, q, n);
		if (negative_a)
			negate_words(r, r, n);
	}
	if (quotient)
		export_words(quotient, q, n);
	if (remainder)
		export_words(remainder, r, n);
}

enum shift_kind { logical_left, logical_right, arithmetic_right, rotate_left, rotate_right };

static void shift_words(uint32_t *z, const uint32_t *a, int n, uint32_t count,
	enum shift_kind kind)
{
	const bool rotate = kind == rotate_left || kind == rotate_right;
	const bool left = kind == logical_left || kind == rotate_left;
	const uint32_t fill = kind == arithmetic_right && (a[n - 1] >> 31) ? UINT32_MAX : 0;
	/* QUIRK: shift counts wrap at the operand width, as rotate counts do.
	 * Evidence: tier 2, observed on macOS 10.14.4 and 26.7.3 (x86_64), and up
	 * to 256 bits on 27.3 (arm64).
	 * Test: test_quirk_shift_counts_wrap.
	 */
	count %= 32 * (unsigned)n;
	const int words = (int)(count / 32);
	const unsigned bits = count % 32;
	for (int i = 0; i < n; ++i)
	{
		const int j = left ? i - words : i + words;
		const int k = j + (left ? -1 : 1);
		const uint32_t main_word = rotate ? a[(j + n) % n] : j < 0 || j >= n ? fill : a[j];
		const uint32_t next_word = rotate ? a[(k + n) % n] : k < 0 || k >= n ? fill : a[k];
		z[i] = left ? main_word << bits : main_word >> bits;
		if (bits)
			z[i] |= left ? next_word >> (32 - bits) : next_word << (32 - bits);
	}
}

static void wide_shift(void *out, const void *input, uint32_t count, size_t n,
	enum shift_kind kind)
{
	uint32_t a[max_words], z[max_words];
	import_words(a, input, n);
	shift_words(z, a, (int)n, count, kind);
	export_words(out, z, n);
}

static vUInt32 vector_shift(vUInt32 input, vUInt8 counts, unsigned n, bool two_counts,
	enum shift_kind kind)
{
	uint32_t a[4], z[4];
	import_words(a, &input, 4);
	/* Each control is the low byte of its storage unit, as observed on macOS 27.3. */
#if __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
	const unsigned first = counts[0];
	const unsigned second = two_counts ? counts[8] : first;
#else
	const unsigned first = counts[15];
	const unsigned second = two_counts ? counts[7] : first;
#endif
	shift_words(z, a, (int)n, first, kind);
	if (n == 2)
		shift_words(z + 2, a + 2, 2, second, kind);
	export_words(&input, z, 4);
	return input;
}

#define VECTOR_SHIFTS(prefix, operation, kind) \
	vUInt32 prefix##64##operation(vUInt32 input, vUInt8 counts) \
	{ return vector_shift(input, counts, 2, false, kind); } \
	vUInt32 prefix##64##operation##2(vUInt32 input, vUInt8 counts) \
	{ return vector_shift(input, counts, 2, true, kind); } \
	vUInt32 prefix##128##operation(vUInt32 input, vUInt8 counts) \
	{ return vector_shift(input, counts, 4, false, kind); }

VECTOR_SHIFTS(vLL, Shift, logical_left)
VECTOR_SHIFTS(vLR, Shift, logical_right)
VECTOR_SHIFTS(vA, Shift, arithmetic_right)
VECTOR_SHIFTS(vL, Rotate, rotate_left)
VECTOR_SHIFTS(vR, Rotate, rotate_right)

#define WIDE_SHIFT(prefix, width, operation, type, kind) \
	void prefix##width##operation(const type *input, uint32_t count, type *result) \
	{ wide_shift(result, input, count, width / 32, kind); }
#define WIDE_SHIFTS(width) \
	WIDE_SHIFT(vLL, width, Shift, vU##width, logical_left) \
	WIDE_SHIFT(vLR, width, Shift, vU##width, logical_right) \
	WIDE_SHIFT(vA, width, Shift, vS##width, arithmetic_right) \
	WIDE_SHIFT(vL, width, Rotate, vU##width, rotate_left) \
	WIDE_SHIFT(vR, width, Rotate, vU##width, rotate_right)

WIDE_SHIFTS(256)
WIDE_SHIFTS(512)
WIDE_SHIFTS(1024)

#define WIDE_ADD_SUB(prefix, width, operation, subtract, saturate, sign) \
	void prefix##width##operation(const prefix##width *a, const prefix##width *b, prefix##width *z) \
	{ add_or_sub(z, a, b, width / 32, subtract, saturate, sign); }
#define WIDE_ARITHMETIC(prefix, width, sign) \
	WIDE_ADD_SUB(prefix, width, Add, false, false, sign) \
	WIDE_ADD_SUB(prefix, width, Sub, true, false, sign) \
	WIDE_ADD_SUB(prefix, width, AddS, false, true, sign) \
	WIDE_ADD_SUB(prefix, width, SubS, true, true, sign) \
	void prefix##width##Neg(const prefix##width *a, prefix##width *z) \
	{ negate(z, a, width / 32); } \
	void prefix##width##HalfMultiply(const prefix##width *a, const prefix##width *b, prefix##width *z) \
	{ multiply(z, a, b, width / 32, false, sign); } \
	void prefix##width##Divide(const prefix##width *a, const prefix##width *b, \
		prefix##width *q, prefix##width *r) \
	{ divide(q, r, a, b, width / 32, sign); } \
	void prefix##width##Mod(const prefix##width *a, const prefix##width *b, prefix##width *r) \
	{ divide(NULL, r, a, b, width / 32, sign); }

WIDE_ARITHMETIC(vU, 256, false)
WIDE_ARITHMETIC(vU, 512, false)
WIDE_ARITHMETIC(vU, 1024, false)
WIDE_ARITHMETIC(vS, 256, true)
WIDE_ARITHMETIC(vS, 512, true)
WIDE_ARITHMETIC(vS, 1024, true)

#define WIDE_MULTIPLY(prefix, width, double_width, sign) \
	void prefix##width##FullMultiply(const prefix##width *a, const prefix##width *b, \
		prefix##double_width *z) \
	{ multiply(z, a, b, width / 32, true, sign); }

WIDE_MULTIPLY(vU, 128, 256, false)
WIDE_MULTIPLY(vU, 256, 512, false)
WIDE_MULTIPLY(vU, 512, 1024, false)
WIDE_MULTIPLY(vS, 128, 256, true)
WIDE_MULTIPLY(vS, 256, 512, true)
WIDE_MULTIPLY(vS, 512, 1024, true)

#define VECTOR_ADD_SUB(prefix, width, operation, input, output, subtract, saturate, sign) \
	output prefix##width##operation(input a, input b) \
	{ \
		output z; \
		for (size_t i = 0; i < sizeof(z); i += width / 8) \
			add_or_sub((char *)&z + i, (const char *)&a + i, (const char *)&b + i, \
				width / 32, subtract, saturate, sign); \
		return z; \
	}
#define VECTOR_ARITHMETIC(prefix, width, type, sign) \
	VECTOR_ADD_SUB(prefix, width, AddS, type, type, false, true, sign) \
	VECTOR_ADD_SUB(prefix, width, SubS, type, type, true, true, sign) \
	type prefix##width##Neg(type a) \
	{ \
		type z; \
		for (size_t i = 0; i < sizeof(z); i += width / 8) \
			negate((char *)&z + i, (const char *)&a + i, width / 32); \
		return z; \
	} \
	type prefix##width##HalfMultiply(type a, type b) \
	{ \
		type z; \
		for (size_t i = 0; i < sizeof(z); i += width / 8) \
			multiply((char *)&z + i, (const char *)&a + i, (const char *)&b + i, \
				width / 32, false, sign); \
		return z; \
	} \
	type prefix##width##Divide(type a, type b, type *r) \
	{ \
		type q, rem; \
		for (size_t i = 0; i < sizeof(q); i += width / 8) \
			divide((char *)&q + i, (char *)&rem + i, (const char *)&a + i, \
				(const char *)&b + i, width / 32, sign); \
		if (r) \
			*r = rem; \
		return q; \
	}

VECTOR_ARITHMETIC(vU, 64, vUInt32, false)
VECTOR_ARITHMETIC(vU, 128, vUInt32, false)
VECTOR_ARITHMETIC(vS, 64, vSInt32, true)
VECTOR_ARITHMETIC(vS, 128, vSInt32, true)
VECTOR_ADD_SUB(vU, 64, Add, vUInt32, vUInt32, false, false, false)
VECTOR_ADD_SUB(vU, 64, Sub, vUInt32, vUInt32, true, false, false)
VECTOR_ADD_SUB(vU, 128, Add, vUInt32, vUInt32, false, false, false)
VECTOR_ADD_SUB(vU, 128, Sub, vUInt32, vUInt32, true, false, false)
VECTOR_ADD_SUB(vS, 64, Add, vSInt32, vUInt32, false, false, true)
VECTOR_ADD_SUB(vS, 64, Sub, vUInt32, vUInt32, true, false, true)
VECTOR_ADD_SUB(vS, 128, Add, vSInt32, vSInt32, false, false, true)
VECTOR_ADD_SUB(vS, 128, Sub, vSInt32, vSInt32, true, false, true)

#define LANE_MULTIPLY(width, ut, st) \
	ut vU##width##HalfMultiply(ut a, ut b) { return a * b; } \
	st vS##width##HalfMultiply(st a, st b) { return (st)((ut)a * (ut)b); }

LANE_MULTIPLY(8, vUInt8, vSInt8)
LANE_MULTIPLY(16, vUInt16, vSInt16)
LANE_MULTIPLY(32, vUInt32, vSInt32)

/* QUIRK: a zero divisor produces a saturated lane quotient and the original
 * dividend as remainder. Evidence: tier 2, observed on macOS 10.14.4 and
 * 26.7.3 (x86_64) and 27.3 (arm64).
 * Test: test_quirk_zero_lane_divisor.
 */
#define LANE_DIVIDE(width, ut, st) \
	ut vU##width##Divide(ut a, ut b, ut *remainder) \
	{ \
		ut q, r; \
		for (size_t i = 0; i < sizeof(ut) * 8 / width; ++i) \
		{ \
			q[i] = b[i] ? a[i] / b[i] : UINT##width##_MAX; \
			r[i] = b[i] ? a[i] % b[i] : a[i]; \
		} \
		if (remainder) \
			*remainder = r; \
		return q; \
	} \
	st vS##width##Divide(st a, st b, st *remainder) \
	{ \
		st q, r; \
		for (size_t i = 0; i < sizeof(st) * 8 / width; ++i) \
		{ \
			if (b[i] == 0) \
			{ \
				q[i] = a[i] < 0 ? INT##width##_MIN : INT##width##_MAX; \
				r[i] = a[i]; \
			} \
			else if (a[i] == INT##width##_MIN && b[i] == -1) \
			{ \
				q[i] = a[i]; \
				r[i] = 0; \
			} \
			else \
			{ \
				q[i] = a[i] / b[i]; \
				r[i] = a[i] % b[i]; \
			} \
		} \
		if (remainder) \
			*remainder = r; \
		return q; \
	}

LANE_DIVIDE(8, vUInt8, vSInt8)
LANE_DIVIDE(16, vUInt16, vSInt16)
LANE_DIVIDE(32, vUInt32, vSInt32)

#define FULL_LANES(prefix, width, type, name, odd, sign) \
	type prefix##width##FullMul##name(type a, type b) \
	{ \
		type z; \
		const size_t bytes = width / 8; \
		/* Even and odd start at the most significant element in the reference. */ \
		const size_t lane = __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__ ? !odd : odd; \
		for (size_t i = 0; i < sizeof(z); i += 2 * bytes) \
			multiply((char *)&z + i, (const char *)&a + i + lane * bytes, \
				(const char *)&b + i + lane * bytes, width / 32, true, sign); \
		return z; \
	}

FULL_LANES(vU, 32, vUInt32, Even, false, false)
FULL_LANES(vU, 32, vUInt32, Odd, true, false)
FULL_LANES(vU, 64, vUInt32, Even, false, false)
FULL_LANES(vU, 64, vUInt32, Odd, true, false)
FULL_LANES(vS, 32, vSInt32, Even, false, true)
FULL_LANES(vS, 32, vSInt32, Odd, true, true)
FULL_LANES(vS, 64, vSInt32, Even, false, true)
FULL_LANES(vS, 64, vSInt32, Odd, true, true)
