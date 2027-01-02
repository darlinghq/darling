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

#include <vDSP/vDSP.h>
#include <limits.h>
#include <math.h>
#include <stddef.h>
#include <stdint.h>


static int wrapInt(unsigned int value)
{
	if (value <= INT_MAX)
		return (int)value;
	return -1 - (int)(UINT_MAX - value);
}

static int divideInt(int a, int b)
{
	// GUESS: these two cases have no representable C quotient.
	if (b == 0)
		return 0;
	if (a == INT_MIN && b == -1)
		return INT_MIN;
	return a / b;
}

static double roundEven(double value)
{
	// Round to even at exact half steps, as observed on macOS 27.3.
	const double lower = floor(value);
	const double fraction = value - lower;
	return lower + (fraction > 0.5 || (fraction == 0.5 && fmod(lower, 2) != 0));
}

static double integerValue(double value, double low, double high, bool nearest)
{
	// NaN gives zero (observed on macOS 27.3). Clamp out-of-domain values
	// before casting so conversion is defined regardless of processor.
	if (isnan(value))
		return 0;
	if (value <= low)
		return low;
	if (value >= high)
		return high;
	return nearest ? roundEven(value) : trunc(value);
}

#define FLOAT_TO_INTEGER(T, I, SUFFIX, WIDTH, LO, HI) \
void vDSP_vfix##WIDTH##SUFFIX(const T *a, vDSP_Stride ia, I *out, vDSP_Stride iout, vDSP_Length n) \
{ \
	for (vDSP_Length i = 0; i < n; ++i) \
		out[(vDSP_Stride)i * iout] = (I)integerValue(a[(vDSP_Stride)i * ia], LO, HI, false); \
} \
void vDSP_vfixr##WIDTH##SUFFIX(const T *a, vDSP_Stride ia, I *out, vDSP_Stride iout, vDSP_Length n) \
{ \
	for (vDSP_Length i = 0; i < n; ++i) \
		out[(vDSP_Stride)i * iout] = (I)integerValue(a[(vDSP_Stride)i * ia], LO, HI, true); \
}

#define INTEGER_TO_FLOAT(T, I, SUFFIX, WIDTH, VALUE) \
void vDSP_vflt##WIDTH##SUFFIX(const I *a, vDSP_Stride ia, T *out, vDSP_Stride iout, vDSP_Length n) \
{ \
	for (vDSP_Length i = 0; i < n; ++i) \
	{ \
		const I input = a[(vDSP_Stride)i * ia]; \
		out[(vDSP_Stride)i * iout] = (T)(VALUE); \
	} \
}

// Read the signed byte representation even on targets where char is unsigned.
static int signedByte(char value)
{
	const unsigned char bits = (unsigned char)value;
	return bits <= SCHAR_MAX ? (int)bits : (int)bits - (UCHAR_MAX + 1);
}

#define CONVERT(T, S) \
	FLOAT_TO_INTEGER(T, char, S, 8, SCHAR_MIN, SCHAR_MAX) \
	FLOAT_TO_INTEGER(T, unsigned char, S, u8, 0, UCHAR_MAX) \
	FLOAT_TO_INTEGER(T, short, S, 16, SHRT_MIN, SHRT_MAX) \
	FLOAT_TO_INTEGER(T, unsigned short, S, u16, 0, USHRT_MAX) \
	FLOAT_TO_INTEGER(T, int, S, 32, INT_MIN, INT_MAX) \
	FLOAT_TO_INTEGER(T, unsigned int, S, u32, 0, UINT_MAX) \
	INTEGER_TO_FLOAT(T, char, S, 8, signedByte(input)) \
	INTEGER_TO_FLOAT(T, unsigned char, S, u8, input) \
	INTEGER_TO_FLOAT(T, short, S, 16, input) \
	INTEGER_TO_FLOAT(T, unsigned short, S, u16, input) \
	INTEGER_TO_FLOAT(T, int, S, 32, input) \
	INTEGER_TO_FLOAT(T, unsigned int, S, u32, input)

CONVERT(float, )
CONVERT(double, D)

void vDSP_vfilli(const int *a, int *out, vDSP_Stride iout, vDSP_Length n)
{
	if (n == 0)
		return;
	const int value = *a;
	for (vDSP_Length i = 0; i < n; ++i)
		out[(vDSP_Stride)i * iout] = value;
}

void vDSP_vabsi(const int *a, vDSP_Stride ia, int *out, vDSP_Stride iout, vDSP_Length n)
{
	for (vDSP_Length i = 0; i < n; ++i)
	{
		const int value = a[(vDSP_Stride)i * ia];
		// GUESS: preserve the two's-complement result at INT_MIN.
		out[(vDSP_Stride)i * iout] = value == INT_MIN ? INT_MIN : value < 0 ? -value : value;
	}
}

void vDSP_vaddi(const int *a, vDSP_Stride ia, const int *b, vDSP_Stride ib, int *out, vDSP_Stride iout, vDSP_Length n)
{
	for (vDSP_Length i = 0; i < n; ++i)
	{
		const int x = a[(vDSP_Stride)i * ia];
		const int y = b[(vDSP_Stride)i * ib];
		out[(vDSP_Stride)i * iout] = wrapInt((unsigned int)x + (unsigned int)y);
	}
}

void vDSP_vdivi(const int *b, vDSP_Stride ib, const int *a, vDSP_Stride ia, int *out, vDSP_Stride iout, vDSP_Length n)
{
	for (vDSP_Length i = 0; i < n; ++i)
	{
		const int x = a[(vDSP_Stride)i * ia];
		const int y = b[(vDSP_Stride)i * ib];
		out[(vDSP_Stride)i * iout] = divideInt(x, y);
	}
}

void vDSP_vsaddi(const int *a, vDSP_Stride ia, const int *b, int *out, vDSP_Stride iout, vDSP_Length n)
{
	for (vDSP_Length i = 0; i < n; ++i)
	{
		const int x = a[(vDSP_Stride)i * ia];
		const int y = *b;
		out[(vDSP_Stride)i * iout] = wrapInt((unsigned int)x + (unsigned int)y);
	}
}

void vDSP_vsdivi(const int *a, vDSP_Stride ia, const int *b, int *out, vDSP_Stride iout, vDSP_Length n)
{
	for (vDSP_Length i = 0; i < n; ++i)
	{
		const int x = a[(vDSP_Stride)i * ia];
		const int y = *b;
		out[(vDSP_Stride)i * iout] = divideInt(x, y);
	}
}

void vDSP_veqvi(const int *a, vDSP_Stride ia, const int *b, vDSP_Stride ib,
                int *out, vDSP_Stride iout, vDSP_Length n)
{
	for (vDSP_Length i = 0; i < n; ++i)
	{
		const unsigned int x = (unsigned int)a[(vDSP_Stride)i * ia];
		const unsigned int y = (unsigned int)b[(vDSP_Stride)i * ib];
		out[(vDSP_Stride)i * iout] = wrapInt(~(x ^ y));
	}
}

// GUESS: packed 24-bit values use native byte order on big-endian hosts.
// The three-byte representation was observed on macOS 27.3 arm64.
static bool littleEndian(void)
{
	const uint16_t one = 1;
	return *(const unsigned char *)&one == 1;
}

static uint32_t read24(const unsigned char bytes[3])
{
	const unsigned low = littleEndian() ? 0 : 2;
	const unsigned high = 2 - low;
	return (uint32_t)bytes[low] | (uint32_t)bytes[1] << 8 | (uint32_t)bytes[high] << 16;
}

static void write24(unsigned char bytes[3], uint32_t value)
{
	const unsigned low = littleEndian() ? 0 : 2;
	const unsigned high = 2 - low;
	bytes[low] = (unsigned char)value;
	bytes[1] = (unsigned char)(value >> 8);
	bytes[high] = (unsigned char)(value >> 16);
}

static int32_t signed24(uint32_t bits)
{
	return (int32_t)bits - ((bits & 0x800000) ? 0x1000000 : 0);
}

#define PACKED_CONVERSION(SUFFIX, T, GET, LO, HI) \
void vDSP_vflt##SUFFIX(const T *a, vDSP_Stride ia, float *out, vDSP_Stride iout, vDSP_Length n) \
{ \
	for (vDSP_Length i = 0; i < n; ++i) \
		out[(vDSP_Stride)i * iout] = (float)GET(read24(a[(vDSP_Stride)i * ia].bytes)); \
} \
void vDSP_vfltsm##SUFFIX(const T *a, vDSP_Stride ia, const float *scale, \
                         float *out, vDSP_Stride iout, vDSP_Length n) \
{ \
	if (n == 0) \
		return; \
	const float gain = *scale; \
	for (vDSP_Length i = 0; i < n; ++i) \
		out[(vDSP_Stride)i * iout] = (float)GET(read24(a[(vDSP_Stride)i * ia].bytes)) * gain; \
} \
void vDSP_vsmfix##SUFFIX(const float *a, vDSP_Stride ia, const float *scale, \
                         T *out, vDSP_Stride iout, vDSP_Length n) \
{ \
	if (n == 0) \
		return; \
	const float gain = *scale; \
	for (vDSP_Length i = 0; i < n; ++i) \
	{ \
		const float sample = a[(vDSP_Stride)i * ia] * gain; \
		const int32_t value = (int32_t)integerValue(sample, LO, HI, false); \
		write24(out[(vDSP_Stride)i * iout].bytes, (uint32_t)value); \
	} \
}

PACKED_CONVERSION(24, vDSP_int24, signed24, -8388608, 8388607)
PACKED_CONVERSION(u24, vDSP_uint24, , 0, 16777215)

static short wrapShort(uint64_t bits)
{
	const uint16_t value = (uint16_t)bits;
	return value <= INT16_MAX ? (short)value : (short)((int32_t)value - 65536);
}

static int wrapWord(uint64_t bits)
{
	return wrapInt((uint32_t)bits);
}

// Unsigned arithmetic keeps the low bits of fixed-point products and sums.
// Shifting out the fraction gives the same low result bits as a signed floor.
#define FIXED_DOT(T, SUFFIX, FRACTION, NARROW) \
void vDSP_dotpr_##SUFFIX(const T *a, vDSP_Stride ia, const T *b, vDSP_Stride ib, T *out, vDSP_Length n) \
{ \
	uint64_t sum = 0; \
	for (vDSP_Length i = 0; i < n; ++i) \
		sum += (uint64_t)a[(vDSP_Stride)i * ia] * (uint64_t)b[(vDSP_Stride)i * ib]; \
	*out = NARROW(sum >> FRACTION); \
} \
void vDSP_dotpr2_##SUFFIX(const T *a, vDSP_Stride ia, const T *b, vDSP_Stride ib, \
                          const T *weights, vDSP_Stride iw, T *outA, T *outB, vDSP_Length n) \
{ \
	uint64_t sumA = 0, sumB = 0; \
	for (vDSP_Length i = 0; i < n; ++i) \
	{ \
		const uint64_t weight = (uint64_t)weights[(vDSP_Stride)i * iw]; \
		sumA += (uint64_t)a[(vDSP_Stride)i * ia] * weight; \
		sumB += (uint64_t)b[(vDSP_Stride)i * ib] * weight; \
	} \
	*outA = NARROW(sumA >> FRACTION); \
	*outB = NARROW(sumB >> FRACTION); \
}

FIXED_DOT(short, s1_15, 15, wrapShort)
FIXED_DOT(int, s8_24, 24, wrapWord)

// QUIRK: the s1_15 ramp wraps its gain at each sample. The s8_24 gain
// retains its high bits during one call and narrows on return.
// macOS 27.3 arm64 black-box observation (tier 2). Test: testFixedRamps.
#define FIXED_RAMP(T, SUFFIX, FRACTION, NARROW, GAIN) \
static void fixedRamp_##SUFFIX(const T *a, const T *b, vDSP_Stride stride, T *start, \
                                const T *step, T *outA, T *outB, vDSP_Stride outStride, \
                                vDSP_Length n, bool add) \
{ \
	if (n == 0) \
		return; \
	uint64_t gain = (uint64_t)*start; \
	const uint64_t delta = (uint64_t)*step; \
	for (vDSP_Length i = 0; i < n; ++i) \
	{ \
		const vDSP_Stride src = (vDSP_Stride)i * stride, dst = (vDSP_Stride)i * outStride; \
		const uint64_t level = (uint64_t)GAIN(gain); \
		const uint64_t x = ((uint64_t)a[src] * level) >> FRACTION; \
		const uint64_t y = b ? ((uint64_t)b[src] * level) >> FRACTION : 0; \
		outA[dst] = NARROW(x + (add ? (uint64_t)outA[dst] : 0)); \
		if (b) \
			outB[dst] = NARROW(y + (add ? (uint64_t)outB[dst] : 0)); \
		gain += delta; \
	} \
	*start = NARROW(gain); \
} \
void vDSP_vrampmul_##SUFFIX(const T *a, vDSP_Stride ia, T *start, const T *step, \
                            T *out, vDSP_Stride iout, vDSP_Length n) \
{ \
	fixedRamp_##SUFFIX(a, NULL, ia, start, step, out, NULL, iout, n, false); \
} \
void vDSP_vrampmul2_##SUFFIX(const T *a, const T *b, vDSP_Stride stride, T *start, \
                             const T *step, T *outA, T *outB, vDSP_Stride outStride, vDSP_Length n) \
{ \
	fixedRamp_##SUFFIX(a, b, stride, start, step, outA, outB, outStride, n, false); \
} \
void vDSP_vrampmuladd_##SUFFIX(const T *a, vDSP_Stride ia, T *start, const T *step, \
                               T *out, vDSP_Stride iout, vDSP_Length n) \
{ \
	fixedRamp_##SUFFIX(a, NULL, ia, start, step, out, NULL, iout, n, true); \
} \
void vDSP_vrampmuladd2_##SUFFIX(const T *a, const T *b, vDSP_Stride stride, T *start, \
                                const T *step, T *outA, T *outB, vDSP_Stride outStride, vDSP_Length n) \
{ \
	fixedRamp_##SUFFIX(a, b, stride, start, step, outA, outB, outStride, n, true); \
}

FIXED_RAMP(short, s1_15, 15, wrapShort, wrapShort)
FIXED_RAMP(int, s8_24, 24, wrapWord, )
