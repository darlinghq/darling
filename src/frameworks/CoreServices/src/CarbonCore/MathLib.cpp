/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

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

// The numerics of MathLib (fp.h) that CarbonCore exports: the binary to decimal conversions num2dec, dec2num, dec2str, str2dec,
// dec2f, dec2s and dec2l and their long double forms, the 80-bit extended format calls, the constant pi, relation, the
// financial functions compound and annuity and the generator randomx. The rest of fp.h (sin, exp, ...) is libm's.
// The financial functions, relation and randomx follow the tables and formulas of Inside Macintosh: PowerPC Numerics
// (chapter 10); tests/src/carboncore_fp.c pins them.
//
// The binary to decimal conversions:
//
// A decimal record holds an unpacked number: the sign, a string of significant digits and the power of ten of the
// last digit. num2dec makes one from a double with the digits the decform asks for, computed from the exact value of
// the double and rounded to nearest, a tie to the even digit. The contract is that of fp.h; the details it leaves open
// (the digits of a zero, infinity and NaN, the string forms, how str2dec reads) come from black-box observation of
// macOS 10.14.4 and are pinned by tests/src/carboncore_decimal.c.

#include <CarbonCore/fp.h>
#include "SaneDecimal.h"
#include "SaneFinancial.h"
#include <algorithm>
#include <climits>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace {

using sane_decimal::exactDecimalOf;
using sane_decimal::roundDigits;
using sane_decimal::Rounded;

// The exact value of a finite, nonzero double
void exactDecimal(double x, std::string* digits, long* exp10)
{
	uint64_t bits;
	memcpy(&bits, &x, sizeof bits);
	int biased = (int) ((bits >> 52) & 0x7FF);
	uint64_t mantissa = bits & 0xFFFFFFFFFFFFFull;
	int exp2;

	if (biased == 0)
		exp2 = -1074;
	else
	{
		mantissa |= 1ull << 52;
		exp2 = biased - 1075;
	}
	exactDecimalOf(mantissa, exp2, digits, exp10);
}

void setDigits(decimal* d, const std::string& digits)
{
	size_t n = std::min<size_t>(digits.size(), SIGDIGLEN);
	d->sig.length = (unsigned char) n;
	memcpy(d->sig.text, digits.data(), n);
	d->sig.text[n] = 0;     // the string ends with a zero byte, the one after the 36th digit is sig.unused
}

}

// The record of a finite, nonzero number from its exact digits and the power of ten of the last one
static void num2decFinite(const decform* f, const std::string& exact, long exp10, decimal* d)
{
	sane_decimal::Digits r = sane_decimal::finiteDigits(f->style != FLOATDECIMAL, f->digits, SIGDIGLEN, exact, exp10);
	setDigits(d, r.digits);
	d->exp = (short) r.exp10;
}

void num2dec(const decform* f, double x, decimal* d)
{
	uint64_t bits;
	memcpy(&bits, &x, sizeof bits);
	d->sgn = (char) (bits >> 63);

	if (std::isnan(x))
	{
		// QUIRK: a NaN is the digit string "N" and four hexadecimal digits: 4000 plus the 13 bits of the NaN's
		// fraction just below its top four (counted from the quiet bit down), so the NaN code survives; the other bits
		// of the fraction, the quiet bit and the sign of the code do not. Not documented. Evidence: black-box
		// observation on macOS 10.14.4 i386 and x86_64 (tier 2), vd-upstream/mac-probes/cb1203-nan-probe.c.
		// Test: tests/src/carboncore_decimal.c (decimal_quirk_nan_text)
		char text[8];
		snprintf(text, sizeof text, "N%04X", (unsigned) (0x4000 | ((bits >> 37) & 0x1FFF)));
		setDigits(d, text);
		return;
	}
	if (std::isinf(x))
	{
		setDigits(d, "I");
		return;
	}
	if (x == 0)
	{
		// the power of ten of a zero is left as it was
		setDigits(d, "0");
		return;
	}

	std::string exact;
	long exp10;
	exactDecimal(std::fabs(x), &exact, &exp10);

	num2decFinite(f, exact, exp10, d);
}

namespace {

bool isDigit(unsigned char c) { return c >= '0' && c <= '9'; }

// The value of the hexadecimal digits after the "N" of a NaN's digit string, taken a digit at a time
unsigned nanWord(const decimal* d)
{
	unsigned word = 0;
	for (int i = 1; i < d->sig.length && i < SIGDIGLEN; i++)
	{
		unsigned c = d->sig.text[i];
		word = word * 16 + (c - '0' - (c > '9' ? 7 : 0));
	}
	return word;
}

}

double dec2num(const decimal* d)
{
	int length = std::min<int>(d->sig.length, SIGDIGLEN);
	double sign = d->sgn ? -1.0 : 1.0;

	if (length > 0 && d->sig.text[0] == 'I')
		return sign * INFINITY;
	if (length > 0 && d->sig.text[0] == 'N')
	{
		// QUIRK: the NaN code of the digit string (the low 13 bits of its hexadecimal number) is put back into the NaN's
		// fraction below the quiet bit, as num2dec took it out; a code of zero gives the default code 0x15. Not
		// documented. Evidence: black-box observation on macOS 10.14.4 i386 and x86_64 (tier 2),
		// vd-upstream/mac-probes/cb1203-nan-probe.c.
		// Test: tests/src/carboncore_decimal.c (decimal_quirk_nan_text)
		uint64_t code = nanWord(d) & 0x1FFF;
		if (code == 0)
			code = 0x15;
		uint64_t bits = 0x7FF8000000000000ull | (code << 37) | ((uint64_t) (d->sgn ? 1 : 0) << 63);
		double nan;
		memcpy(&nan, &bits, sizeof nan);
		return nan;
	}

	std::string text;
	for (int i = 0; i < length; i++)
		if (isDigit(d->sig.text[i]))
			text += (char) d->sig.text[i];
	if (text.empty())
		return sign * 0.0;
	text += "e" + std::to_string((int) d->exp);
	return sign * strtod(text.c_str(), NULL);
}

float dec2f(const decimal* d)
{
	return (float) dec2num(d);
}

// A whole number of the given range from a decimal: rounded to nearest, a tie to the even number; a NaN
// and a number out of the range give the most negative number.
static long wholeNumber(const decimal* d, long minimum, long maximum)
{
	double v = dec2num(d);
	if (std::isnan(v))
		return minimum;
	double rounded = std::nearbyint(v);
	if (rounded < (double) minimum || rounded > (double) maximum)
		return minimum;
	return (long) rounded;
}

short dec2s(const decimal* d)
{
	return (short) wholeNumber(d, SHRT_MIN, SHRT_MAX);
}

long dec2l(const decimal* d)
{
	return wholeNumber(d, INT_MIN, INT_MAX);
}

void dec2str(const decform* f, const decimal* d, char* s)
{
	const bool fixed = f->style != FLOATDECIMAL;
	const int length = std::min<int>(d->sig.length, SIGDIGLEN);
	const long digitsWanted = std::max<long>(0, f->digits);
	std::string out;

	if (length > 0 && (d->sig.text[0] == 'I' || d->sig.text[0] == 'N'))
	{
		if (d->sgn)
			out = "-";
		else if (!fixed)
			out = " ";
		if (d->sig.text[0] == 'I')
			out += "INF";
		else
		{
			char code[16];
			snprintf(code, sizeof code, "NAN(%03u)", nanWord(d) & 0xFF);
			out += code;
		}
		strcpy(s, out.c_str());
		return;
	}

	std::string digits((const char*) d->sig.text, (size_t) length);
	// a zero (the digit 0 alone) has no power of ten
	const long exp10 = (length == 1 && digits == "0") ? 0 : d->exp;
	if (!fixed)
	{
		out = sane_decimal::formatFloat(d->sgn != 0, digits, exp10, digitsWanted, 72);
		strcpy(s, out.c_str());
		return;
	}

	// QUIRK: a fixed string longer than 79 characters (not counting the sign, counting the point) is not written, the
	// string is "?" instead. Not documented beyond the size DECSTROUTLEN of the buffer. Evidence: black-box
	// observation on macOS 10.14.4 x86_64 (tier 2), vd-upstream/mac-probes/cb1203-decstr-limit-probe.c.
	// Test: tests/src/carboncore_decimal.c (decimal_quirk_fixed_overflow_question_mark)
	if (!sane_decimal::formatFixed(d->sgn != 0, digits, exp10, digitsWanted, 79, &out))
		out = "?";
	strcpy(s, out.c_str());
}

void str2dec(const char* s, short* ix, decimal* d, short* vp)
{
	// The decimal of a string that is not a number is the NaN with code 17 (the number was invalid), as ever with the sign seen
	// the scan reads a character only after the ones before it are not the end of the string
	auto at = [s](size_t i) { return (unsigned char) s[i]; };
	size_t start = (size_t) std::max<short>(*ix, 0);
	sane_decimal::Scan r = sane_decimal::scanDecimal(at, start);

	d->sgn = r.negative;
	d->exp = 0;
	setDigits(d, "N0011");
	switch (r.kind)
	{
		case sane_decimal::Scan::Invalid:
			*vp = r.validPrefix;
			return;
		case sane_decimal::Scan::Infinity:
			setDigits(d, "I");
			break;
		case sane_decimal::Scan::NaN:
		{
			char text[8];
			snprintf(text, sizeof text, "N%04X", 0x4000 | r.nanCode);
			setDigits(d, text);
			break;
		}
		case sane_decimal::Scan::Number:
		{
			std::string digits = r.digits;
			long exp10 = r.exp10;
			if (digits.size() > SIGDIGLEN)
			{
				Rounded rounded = roundDigits(digits, 0, SIGDIGLEN, true);
				digits = rounded.digits;
				exp10 += rounded.exp10;
			}
			exp10 = std::max<long>(SHRT_MIN, std::min<long>(SHRT_MAX, exp10));
			setDigits(d, digits);
			d->exp = (short) exp10;
			break;
		}
	}
	*ix = (short) r.end;
	*vp = r.validPrefix;
}

// ---- The 80-bit extended format

static uint16_t bigEndianWord(uint16_t v)
{
#if defined(__LITTLE_ENDIAN__) || (defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__)
	return (uint16_t) ((v >> 8) | (v << 8));
#else
	return v;
#endif
}

void dtox80(const double* x, extended80* x80)
{
	uint64_t bits;
	memcpy(&bits, x, sizeof(bits));

	uint16_t sign = (uint16_t) (bits >> 63) << 15;
	int exp = (int) ((bits >> 52) & 0x7ff);
	uint64_t frac = bits & ((1ull << 52) - 1);
	uint16_t outExp;
	uint64_t mant;

	if (exp == 0x7ff)
	{
		// an infinity has only the integer bit, a NaN keeps its payload
		outExp = 0x7fff;
		mant = 0x8000000000000000ull | (frac << 11);
	}
	else if (exp == 0)
	{
		if (frac == 0)
		{
			outExp = 0;
			mant = 0;
		}
		else
		{
			// a double subnormal is a normal number in this format
			int shift = 0;
			while (!(frac & (1ull << 52)))
			{
				frac <<= 1;
				shift++;
			}
			outExp = (uint16_t) (1 - 1023 - shift + 16383);
			mant = frac << 11;
		}
	}
	else
	{
		outExp = (uint16_t) (exp - 1023 + 16383);
		mant = 0x8000000000000000ull | (frac << 11);
	}

	x80->exp = (short) bigEndianWord((uint16_t) (sign | outExp));
	for (int i = 0; i < 4; i++)
		x80->man[i] = bigEndianWord((uint16_t) (mant >> (48 - 16 * i)));
}

double x80tod(const extended80* x80)
{
	uint16_t expWord = bigEndianWord((uint16_t) x80->exp);
	uint64_t mant = 0;
	for (int i = 0; i < 4; i++)
		mant = (mant << 16) | bigEndianWord(x80->man[i]);

	uint64_t sign = (uint64_t) (expWord >> 15) << 63;
	int exp = expWord & 0x7fff;
	uint64_t bits;

	if (exp == 0x7fff)
	{
		uint64_t frac = (mant << 1) >> 12; // the payload of a NaN, below its integer and quiet bits
		if ((mant << 1) == 0)
			bits = sign | (0x7ffull << 52);
		else
			bits = sign | (0x7ffull << 52) | (1ull << 51) | frac;
	}
	else if (mant == 0)
		bits = sign;
	else
	{
		// normalize, so that the value is mant * 2^(e - 63) with the top bit of mant set
		int shift = __builtin_clzll(mant);
		mant <<= shift;
		long e = (exp == 0 ? 1 : exp) - 16383 - shift;

		if (e > 1023)
			bits = sign | (0x7ffull << 52);
		else
		{
			int drop = 11; // 64 bits of significand to the 53 of a double
			if (e < -1022)
				drop += (int) (-1022 - e);

			uint64_t keep, rest, half;
			if (drop >= 65)
			{
				keep = 0;
				rest = 0;
				half = 1;
			}
			else if (drop == 64)
			{
				keep = 0;
				rest = mant;
				half = 1ull << 63;
			}
			else
			{
				keep = mant >> drop;
				rest = mant & ((1ull << drop) - 1);
				half = 1ull << (drop - 1);
			}
			if (rest > half || (rest == half && (keep & 1)))
				keep++;

			if (e >= -1022)
			{
				if (keep == (1ull << 53))
				{
					keep >>= 1;
					e++;
				}
				if (e > 1023)
					bits = sign | (0x7ffull << 52);
				else
					bits = sign | ((uint64_t) (e + 1023) << 52) | (keep & ((1ull << 52) - 1));
			}
			else
				bits = sign | keep; // a subnormal, which rounds up into the smallest normal number by itself
		}
	}

	double rv;
	memcpy(&rv, &bits, sizeof(rv));
	return rv;
}

// ---- The long double forms of the conversions

long double dec2numl(const decimal* d)
{
	int length = std::min<int>(d->sig.length, SIGDIGLEN);
	if (length > 0 && (d->sig.text[0] == 'I' || d->sig.text[0] == 'N'))
		return (long double) dec2num(d);

#if __LDBL_MANT_DIG__ == 64 || __LDBL_MANT_DIG__ == 106
	// the 80-bit extended format, or the pair of doubles of PowerPC: the digits read with all the bits of the format
	std::string text;
	for (int i = 0; i < length; i++)
		if (isDigit(d->sig.text[i]))
			text += (char) d->sig.text[i];
	long double sign = d->sgn ? -1.0L : 1.0L;
	if (text.empty())
		return sign * 0.0L;
	text += "e" + std::to_string((int) d->exp);
	return sign * strtold(text.c_str(), NULL);
#else
	// a long double that is a double
	return (long double) dec2num(d);
#endif
}

void num2decl(const decform* f, long double x, decimal* d)
{
#if __LDBL_MANT_DIG__ == 64
	// the 80-bit extended format: its finite numbers have a 64-bit significand, which gives the exact digits
	if (std::isfinite(x) && x != 0)
	{
		int exp2;
		long double fraction = frexpl(std::fabs(x), &exp2);   // 0.5 <= fraction < 1
		uint64_t mantissa = (uint64_t) ldexpl(fraction, 64);
		std::string exact;
		long exp10;
		exactDecimalOf(mantissa, exp2 - 64, &exact, &exp10);
		d->sgn = (char) (std::signbit(x) ? 1 : 0);
		num2decFinite(f, exact, exp10, d);
		return;
	}
#endif
	// a zero, an infinity or a NaN has the record of the double of it; elsewhere the long double is a double
	num2dec(f, (double) x, d);
}

// ---- The extended format and the long double

// The value of the sign, biased exponent and 64-bit significand of the 80-bit format as a long double
static long double extendedValue(bool negative, int biased, uint64_t mantissa)
{
	long double v;
	if (biased == 0x7FFF)
	{
		if ((mantissa << 1) == 0)
			v = (long double) INFINITY;
		else
			v = (long double) NAN;
	}
	else
	{
		// the value is mantissa * 2^(biased - 16383 - 63), a denormal (biased 0) has the exponent of biased 1
		int e = (biased == 0 ? 1 : biased) - 16383 - 63;
		v = ldexpl((long double) mantissa, e);
	}
	return negative ? -v : v;
}

void x80told(const extended80* x80, long double* x)
{
	uint16_t expWord = bigEndianWord((uint16_t) x80->exp);
	uint64_t mant = 0;
	for (int i = 0; i < 4; i++)
		mant = (mant << 16) | bigEndianWord(x80->man[i]);
	*x = extendedValue(expWord >> 15, expWord & 0x7FFF, mant);
}

void ldtox80(const long double* x, extended80* x80)
{
	long double v = *x;
	uint16_t sign = std::signbit(v) ? 0x8000 : 0;
	uint16_t biased;
	uint64_t mant;

	if (std::isnan(v))
	{
		biased = 0x7FFF;
		mant = 0xC000000000000000ull;
	}
	else if (std::isinf(v))
	{
		biased = 0x7FFF;
		mant = 0x8000000000000000ull;
	}
	else if (v == 0)
	{
		biased = 0;
		mant = 0;
	}
	else
	{
		int e;
		long double fraction = frexpl(std::fabs(v), &e);   // 0.5 <= fraction < 1
		long double scaled = rintl(ldexpl(fraction, 64));
		if (scaled >= 18446744073709551616.0L)
		{
			// rounding to 64 bits carried into a new bit
			scaled = ldexpl(scaled, -1);
			e++;
		}
		mant = (uint64_t) scaled;
		long biasedExp = (long) e - 1 + 16383;
		if (biasedExp >= 0x7FFF)
		{
			biased = 0x7FFF;
			mant = 0x8000000000000000ull;
		}
		else if (biasedExp >= 1)
			biased = (uint16_t) biasedExp;
		else
		{
			// a denormal: the significand moves right, rounded to nearest, a tie to the even number
			long shift = 1 - biasedExp;
			if (shift >= 65)
				mant = 0;
			else
			{
				uint64_t half = 1ull << (shift - 1);
				uint64_t rest = shift == 64 ? mant : (mant & ((1ull << shift) - 1));
				uint64_t keep = shift == 64 ? 0 : (mant >> shift);
				if (rest > half || (rest == half && (keep & 1)))
					keep++;
				mant = keep;
			}
			// a denormal that rounded up to the smallest normal number has the exponent 1
			biased = (mant >> 63) ? 1 : 0;
		}
	}

	x80->exp = (short) bigEndianWord((uint16_t) (sign | biased));
	for (int i = 0; i < 4; i++)
		x80->man[i] = bigEndianWord((uint16_t) (mant >> (48 - 16 * i)));
}

// ---- Constants, comparison and the financial and random functions

extern "C" {
const double_t pi = 3.14159265358979323846264338327950288L;
#if !__LP64__
double scalbl(double x, double n) { return scalb(x, n); }
#endif
}

static relop relationOf(bool greater, bool less, bool equal)
{
	return greater ? GREATERTHAN : less ? LESSTHAN : equal ? EQUALTO : UNORDERED;
}

relop relation(double_t x, double_t y)
{
	// the quiet comparisons: a quiet NaN is unordered without an exception, a signaling NaN raises invalid
	return relationOf(__builtin_isgreater(x, y), __builtin_isless(x, y), x == y);
}

relop relationl(long double x, long double y)
{
	return relationOf(__builtin_isgreater(x, y), __builtin_isless(x, y), x == y);
}

namespace {

// The special results of the financial functions raise the exceptions of the Numerics tables with real operations
double_t invalidResult()
{
	volatile double_t zero = 0;
	return zero / zero;
}

double_t divideByZeroResult()
{
	volatile double_t zero = 0;
	volatile double_t one = 1;
	return one / zero;
}

}

namespace {

// The numeric type of the shared special cases of the financial functions (SaneFinancial.h), on double_t
struct FinancialNum
{
	bool isNaN(double_t x) const { return std::isnan(x); }
	bool isInf(double_t x) const { return std::isinf(x); }
	bool isZero(double_t x) const { return x == 0; }
	bool less(double_t x, double_t y) const { return x < y; }
	bool equal(double_t x, double_t y) const { return x == y; }
	double_t integer(int i) const { return (double_t) i; }
	double_t infinity(bool negative) const { return negative ? -(double_t) INFINITY : (double_t) INFINITY; }
	double_t firstNaN(double_t r, double_t n) const { return r + n; }      // the first NaN, quieted
	double_t reciprocal(double_t r) const { return 1 / r; }
	double_t invalid() const { return invalidResult(); }
	double_t divideByZero() const { return divideByZeroResult(); }

	// (1 + r)^n as exp(n * log1p(r)), which does not round 1 + r first; in the long double for the extra digits
	double_t compoundValue(double_t r, double_t n) const { return (double_t) expl(n * log1pl((long double) r)); }

	// (1 - (1 + r)^-n) / r as -expm1(-n * log1p(r)) / r
	double_t annuityValue(double_t r, double_t n) const
	{
		long double x = log1pl((long double) r);
		return (double_t) (-expm1l(-(long double) n * x) / r);
	}
};

}

double_t compound(double_t r, double_t n)
{
	FinancialNum num;
	return sane_financial::compound(num, r, n);
}

double_t annuity(double_t r, double_t n)
{
	FinancialNum num;
	return sane_financial::annuity(num, r, n);
}

double_t randomx(double_t* x)
{
	// 7^5 and 2^31 - 1: the product of the largest seed and the multiplier is below 2^53, so the double arithmetic is exact
	double_t next = std::fmod((double_t) sane_financial::kRandomMultiplier * *x, (double_t) sane_financial::kRandomModulus);
	*x = next;
	return next;
}

#if defined(__ppc__)
// The positive infinity of a double, the INFINITY of MathLib's fp.h. On PowerPC this function is CarbonCore's: the PowerPC libm leaves
// the double version to its CarbonCore build (BUILDING_FOR_CARBONCORE_LEGACY in src/libm/Source/PowerPC/fpmacros.c) and has only
// __inff, so a CFM program that imports __inf from CarbonLib or MathLib finds it here. The Intel libm has its own.
extern "C" double __inf(void)
{
	return HUGE_VAL;
}
#endif
