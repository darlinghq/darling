/*
This file is part of Darling.

Copyright (C) 2012-2013 Lubos Dolezel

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

#include <CarbonCore/FixMath.h>
#include <cmath>
#include <limits>

namespace Darling
{
	static const int32_t InfPlus = std::numeric_limits<int32_t>::max();
	static const int32_t InfMinus = std::numeric_limits<int32_t>::min();
	static const int32_t FixedRatio = 0x10000;
	static const int32_t FractRatio = 0x40000000;

	template <typename T> int32_t checkNumberBounds(T t)
	{
		if (t < -0x1p31f)
			return InfMinus;
		else if (t > 0x1p31f)
			return InfPlus;
		else
			return int32_t(t);
	}


}


float FixedToFloat(Fixed f)
{
	return float(f) / Darling::FixedRatio;
}

Fixed FloatToFixed(float f)
{
	return Darling::checkNumberBounds(f * Darling::FixedRatio);
}

Fract FloatToFract(float f)
{
	return Darling::checkNumberBounds(f * Darling::FractRatio);
}

float FractToFloat(Fract f)
{
	return float(f) / Darling::FractRatio;
}

// The fixed-point operations are integer arithmetic on 64 bits: Fixed has 16 fraction bits and Fract 30, and a result that does not
// fit saturates to $7FFFFFFF or $80000000 as Inside Macintosh's Toolbox Utilities documents for the conversions and for FracMul.

static int32_t saturate(int64_t v)
{
	return v > INT32_MAX ? INT32_MAX : v < INT32_MIN ? INT32_MIN : int32_t(v);
}

// v / 2^bits rounded to the nearest integer, halves toward positive infinity (the arithmetic shift of v + half).
static int64_t roundShift(int64_t v, int bits)
{
	return (v + (int64_t(1) << (bits - 1))) >> bits;
}

// (a * b) / 2^bits, rounded to the nearest; the choice of rounding is GUESS TU1 (src/frameworks/Carbon/Classic/GUESS.tsv): the documentation does not give it.
static int32_t mulShift(int32_t a, int32_t b, int bits)
{
	return saturate(roundShift(int64_t(a) * int64_t(b), bits));
}

// (a * 2^bits) / b, rounded to the nearest, halves away from zero (GUESS TU1). A zero divisor gives the saturated value of the sign of a
// (zero for 0 / 0: GUESS TU2).
static int32_t divShift(int32_t a, int32_t b, int bits)
{
	if (b == 0)
		return a > 0 ? INT32_MAX : a < 0 ? INT32_MIN : 0;
	uint64_t num = (a < 0 ? uint64_t(-int64_t(a)) : uint64_t(a)) << bits;
	uint64_t den = b < 0 ? uint64_t(-int64_t(b)) : uint64_t(b);
	int64_t q = int64_t((num + den / 2) / den);
	return saturate((a < 0) != (b < 0) ? -q : q);
}

Fixed FixRatio(short n, short denominator)
{
	return divShift(n, denominator, 16);
}

Fixed FixMul(Fixed a, Fixed b)
{
	return mulShift(a, b, 16);
}

// Rounded to the nearest, halves up (4.5 gives 5 and -3.5 gives -3); a result beyond an INTEGER saturates (GUESS TU3).
short FixRound(Fixed f)
{
	int64_t v = roundShift(f, 16);
	return v > INT16_MAX ? INT16_MAX : short(v);
}

// Fract has 30 fraction bits and Fixed 16, so the value is shifted by 14 (saturating on the way up, rounding on the way down).
Fract Fix2Frac(Fixed f)
{
	return saturate(int64_t(f) * (int64_t(1) << 14));
}

// The nearest LONGINT; halves go to the one with the higher absolute value.
int32_t Fix2Long(Fixed f)
{
	int64_t v = f;
	return int32_t(v < 0 ? -((-v + 0x8000) >> 16) : (v + 0x8000) >> 16);
}

Fixed Long2Fix(int32_t v)
{
	return saturate(int64_t(v) * Darling::FixedRatio);
}

Fixed Frac2Fix(Fract f)
{
	return saturate(roundShift(f, 14));
}

Fract FracMul(Fract x, Fract y)
{
	return mulShift(x, y, 30);
}

Fixed FixDiv(Fixed x, Fixed y)
{
	return divShift(x, y, 16);
}

Fract FracDiv(Fract x, Fract y)
{
	return divShift(x, y, 30);
}

// The argument is read as unsigned, 0 up to 4 - 2^-30, and the root is unsigned, 0 up to 2: the integer nearest to the square root of
// x * 2^30. n ends as what the integer below the root leaves over; the root is nearer to the next one when that is more than the integer.
Fract FracSqrt(Fract x)
{
	uint64_t n = uint64_t(uint32_t(x)) << 30;
	uint64_t root = 0, bit = uint64_t(1) << 62;

	while (bit > n)
		bit >>= 2;
	for (; bit != 0; bit >>= 2) {
		if (n >= root + bit) {
			n -= root + bit;
			root = (root >> 1) + bit;
		} else
			root >>= 1;
	}
	if (n > root)
		root++;
	return int32_t(uint32_t(root));
}

// The angle is a Fixed number of radians; the result is the Fract sine or cosine.
Fract FracSin(Fixed x)
{
	return FloatToFract(sinf(FixedToFloat(x)));
}

Fract FracCos(Fixed x)
{
	return FloatToFract(cosf(FixedToFloat(x)));
}

// The arctangent of y / x: the angle of the point (x, y) in Fixed radians, from -pi to pi.
Fixed FixATan2(int32_t x, int32_t y)
{
	return Fixed(lround(atan2(y, x) * Darling::FixedRatio));
}

double Frac2X(Fract f)
{
	return double(f) / Darling::FractRatio;
}

double Fix2X(Fract f)
{
	return double(f) / Darling::FixedRatio;
}

Fixed X2Fix(double d)
{
	return Darling::checkNumberBounds(d * Darling::FixedRatio);
}

Fract X2Frac(double d)
{
	return Darling::checkNumberBounds(d * Darling::FractRatio);
}

short WideCompare(const wide* a, const wide* b)
{
	if (*reinterpret_cast<const int64_t*>(a) > *reinterpret_cast<const int64_t*>(b))
		return 1;
	else if (*reinterpret_cast<const int64_t*>(a) < *reinterpret_cast<const int64_t*>(b))
		return -1;
	else
		return 0;
}

wide* WideAdd(wide* dst, const wide* val)
{
	*reinterpret_cast<int64_t*>(dst) += *reinterpret_cast<const int64_t*>(val);
	return dst;
}

wide* WideSubtract(wide* dst, const wide* val)
{
	*reinterpret_cast<int64_t*>(dst) -= *reinterpret_cast<const int64_t*>(val);
	return dst;
}

wide* WideNegate(wide* val)
{
	*reinterpret_cast<int64_t*>(val) = -*reinterpret_cast<int64_t*>(val);
	return val;
}

wide* WideShift(wide* dst, int32_t shift) // rounds upwards
{
	int64_t result, mask;
	bool round;

	if (shift >= 0)
	{
		result = *(reinterpret_cast<int64_t*>(dst)) >> shift;
		mask = result << shift;
	}
	else
	{
		result = *(reinterpret_cast<int64_t*>(dst)) << (-shift);
		mask = result >> (-shift);
	}
	
	round = ((*reinterpret_cast<int64_t*>(dst)) & ~mask) != 0;

	if (round)
		result++;
	*reinterpret_cast<int64_t*>(dst) = result;

	return dst;
}

uint32_t WideSquareRoot(const wide* val)
{
	return (uint32_t) sqrt(*reinterpret_cast<const int64_t*>(val));
}

wide* WideMultiply(int32_t a, int32_t b, wide* dst)
{
	*reinterpret_cast<int64_t*>(dst) = int64_t(a) * int64_t(b);
	return dst;
}

int32_t WideDivide(const wide* divd, int32_t divs, int32_t* remainder)
{
	if (remainder)
		*remainder = *reinterpret_cast<const int64_t*>(divd) % divs;
	return int32_t(*reinterpret_cast<const int64_t*>(divd) / divs);
}

wide* WideWideDivide(wide* divd, int32_t divs, int32_t* remainder)
{
	if (remainder)
		*remainder = *reinterpret_cast<int64_t*>(divd) % divs;
	*reinterpret_cast<int64_t*>(divd) /= divs;
	return divd;
}

wide* WideBitShift(wide* dst, int32_t shift)
{
	// positive -> right
	// negative -> left
	
	if (shift >= 0)
		*reinterpret_cast<int64_t*>(dst) >>= shift;
	else
		*reinterpret_cast<int64_t*>(dst) <<= (-shift);

	return dst;
}

UnsignedFixed UnsignedFixedMulDiv(UnsignedFixed a, UnsignedFixed mul, UnsignedFixed div)
{
	// Is this correct?
	return uint64_t(a) * uint64_t(mul) / uint64_t(div);
}

