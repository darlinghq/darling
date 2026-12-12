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

// The decimal arithmetic that the SANE decimal conversions share: the exact decimal value of a binary number, rounding of
// digit strings, the scanner of numeric text and the formatter of decimal records. It is plain C++ over strings of digits,
// with no dependency on a numeric type or on the layout of a decimal record, so that CarbonCore's fp.h (MathLib.cpp, the
// PowerPC numerics: a record of up to 36 digits) and the 68k SANE packages in libdarling-m68k (FP68K's binary-decimal
// conversions and DecStr68K: a record of up to 20 digits) compute the same results from the same code. Each caller keeps
// the encoding of its own record, of NaNs, and its limits.
//
// Sources: Apple Numerics Manual (2nd ed.), chapter 3 and chapter 25; Inside Macintosh: PowerPC Numerics, chapter 4; the
// behavior that the documents leave open comes from black-box observation (see MathLib.cpp and tests/src/carboncore_decimal.c).

#ifndef _DARLING_SANE_DECIMAL_H_
#define _DARLING_SANE_DECIMAL_H_

#include <algorithm>
#include <climits>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

namespace sane_decimal {

// The string type of the digits. A program that owns its allocation (libdarling-m68k replaces operator new for its own use) cannot let
// the C++ library's out-of-line string code allocate behind its back, and sets SANE_DECIMAL_ALLOCATOR to an allocator of its own, which
// makes the string a type that is compiled in place.
#ifndef SANE_DECIMAL_ALLOCATOR
#define SANE_DECIMAL_ALLOCATOR std::allocator<char>
#endif
typedef std::basic_string<char, std::char_traits<char>, SANE_DECIMAL_ALLOCATOR> String;

// An unsigned number of any size as base 10^9 limbs, least significant first. All that is needed is
// multiplying by a small number and printing in decimal.
class BigNumber
{
public:
	explicit BigNumber(uint64_t value)
	{
		while (value)
		{
			m_limbs.push_back((uint32_t) (value % 1000000000u));
			value /= 1000000000u;
		}
	}

	void multiply(uint32_t factor)
	{
		uint64_t carry = 0;
		for (uint32_t& limb : m_limbs)
		{
			uint64_t v = (uint64_t) limb * factor + carry;
			limb = (uint32_t) (v % 1000000000u);
			carry = v / 1000000000u;
		}
		while (carry)
		{
			m_limbs.push_back((uint32_t) (carry % 1000000000u));
			carry /= 1000000000u;
		}
	}

	String toString() const
	{
		if (m_limbs.empty())
			return "0";
		char buffer[16];
		String out;
		snprintf(buffer, sizeof buffer, "%u", m_limbs.back());
		out = buffer;
		for (size_t i = m_limbs.size() - 1; i-- > 0; )
		{
			snprintf(buffer, sizeof buffer, "%09u", m_limbs[i]);
			out += buffer;
		}
		return out;
	}

private:
	std::vector<uint32_t> m_limbs;
};

// The exact value of mantissa * 2^exp2: the digits (no leading zero) and the power of ten of the last one
inline void exactDecimalOf(uint64_t mantissa, int exp2, String* digits, long* exp10)
{
	BigNumber number(mantissa);
	if (exp2 >= 0)
	{
		for (; exp2 >= 28; exp2 -= 28)
			number.multiply(1u << 28);
		number.multiply(1u << exp2);
		*exp10 = 0;
	}
	else
	{
		// m / 2^k is m * 5^k / 10^k
		int k = -exp2;
		*exp10 = -k;
		for (; k >= 12; k -= 12)
			number.multiply(244140625u);   // 5^12
		uint32_t rest = 1;
		while (k-- > 0)
			rest *= 5;
		number.multiply(rest);
	}
	*digits = number.toString();
}

// How the digits that are dropped round the ones that are kept, for the sign of the number: the directed rounding directions of
// SANE (upward, downward) come down to one of the last two, as the number is positive or negative
enum class Rounding { Nearest, AwayFromZero, TowardZero };

struct Rounded
{
	String digits;
	long exp10;
	bool carried;   // the digits became 1 followed by zeros and have one more digit than asked
};

// Rounds the digits to the first `keep` ones (0 < keep), by default to nearest, a tie to the even digit; digits are exact.
// With dropOnCarry a carry out of the first digit gives keep digits and a power of ten more, otherwise keep + 1 digits.
inline Rounded roundDigits(const String& digits, long exp10, size_t keep, bool dropOnCarry, Rounding mode = Rounding::Nearest)
{
	Rounded r;
	r.carried = false;
	if (keep >= digits.size())
	{
		r.digits = digits + String(keep - digits.size(), '0');
		r.exp10 = exp10 - (long) (keep - digits.size());
		return r;
	}

	r.digits = digits.substr(0, keep);
	r.exp10 = exp10 + (long) (digits.size() - keep);

	bool up;
	char first = digits[keep];
	if (mode != Rounding::Nearest)
	{
		bool inexact = false;
		for (size_t i = keep; i < digits.size(); i++)
			inexact = inexact || digits[i] != '0';
		up = inexact && mode == Rounding::AwayFromZero;
	}
	else if (first != '5')
		up = first > '5';
	else
	{
		bool rest = false;
		for (size_t i = keep + 1; i < digits.size(); i++)
			rest = rest || digits[i] != '0';
		up = rest || ((r.digits.back() - '0') & 1);
	}

	if (up)
	{
		size_t i = r.digits.size();
		while (i > 0 && r.digits[i - 1] == '9')
			r.digits[--i] = '0';
		if (i > 0)
			r.digits[i - 1]++;
		else
		{
			r.carried = true;
			if (dropOnCarry)
			{
				r.digits = "1" + String(keep - 1, '0');
				r.exp10++;
			}
			else
				r.digits = "1" + String(keep, '0');
		}
	}
	return r;
}

// The digits of a decimal record and the power of ten of the last one
struct Digits
{
	String digits;
	long exp10 = 0;
	bool tooBig = false;   // a fixed style that needs more than maxSig digits: digits holds maxSig of them, rounded
};

// The record of a finite, nonzero number from its exact digits and the power of ten of the last one: with the
// floating style, `count` significant digits (1 to maxSig); with the fixed style, the digits that end `count`
// places after the point (a negative count rounds to the left of it).
inline Digits finiteDigits(bool fixed, long count, size_t maxSig, const String& exact, long exp10, Rounding mode = Rounding::Nearest)
{
	Digits out;
	if (!fixed)
	{
		long n = std::max<long>(1, std::min<long>(count, (long) maxSig));
		Rounded r = roundDigits(exact, exp10, (size_t) n, true, mode);
		out.digits = r.digits;
		out.exp10 = r.exp10;
		return out;
	}

	// round at the count-th place after the point; at most maxSig digits are kept, then it is rounded there
	long places = count;
	long keep = (long) exact.size() + exp10 + places;
	if (keep > (long) maxSig)
	{
		Rounded r = roundDigits(exact, exp10, maxSig, true, mode);
		out.digits = r.digits;
		out.exp10 = r.exp10;
		out.tooBig = true;
		return out;
	}

	bool one = false;
	if (mode != Rounding::Nearest)
	{
		// the value is below one unit of the last place, and not zero: it rounds up unless it goes toward zero
		one = keep <= 0 && mode == Rounding::AwayFromZero;
	}
	else if (keep == 0)
	{
		// the value is below one unit of the last place and rounds up only if it is above half of it
		char first = exact[0];
		bool rest = false;
		for (size_t i = 1; i < exact.size(); i++)
			rest = rest || exact[i] != '0';
		one = first > '5' || (first == '5' && rest);
	}
	if (keep <= 0 && !one)
	{
		out.digits = "0";
		out.exp10 = -places;
		return out;
	}
	if (keep <= 0)
	{
		out.digits = "1";
		out.exp10 = -places;
		return out;
	}
	Rounded r = roundDigits(exact, exp10, (size_t) keep, keep >= (long) maxSig, mode);
	out.digits = r.digits;
	out.exp10 = r.exp10;
	return out;
}

// The value of the hexadecimal digits of a NaN's digit string (after the "N"), taken a digit at a time
inline bool isDigit(unsigned char c) { return c >= '0' && c <= '9'; }

// ---- The scanner

struct Scan
{
	enum Kind { Invalid, Infinity, NaN, Number };

	Kind kind = Invalid;
	bool negative = false;
	unsigned nanCode = 0;
	String digits;     // a Number: the digits without the zeros in front and at the end ("0" for a zero)
	long exp10 = 0;         // a Number: the power of ten of the last digit, clamped to a 16-bit integer
	bool moved = false;     // the index moves, to `end`; false: no numeric text, the index stays
	size_t end = 0;         // the position after the numeric text
	bool validPrefix = false;
};

namespace detail {

template <class At>
bool wordAt(const At& at, size_t pos, const char* word, size_t* matched)
{
	size_t i = 0;
	while (word[i] && at(pos + i) && (at(pos + i) | 0x20) == (unsigned char) word[i])
		i++;
	*matched = i;
	return word[i] == 0;
}

}

// Scans a number of the syntax of the Numerics Manual (Table 3-2) from position `pos` of the text that `at(i)` gives,
// the character i or 0 past its end. The longest numeric text is taken; the result says whether the text from
// `pos` is a valid numeric string or the start of one.
template <class At>
Scan scanDecimal(const At& at, size_t pos)
{
	Scan r;
	bool validPrefix = false;

	while (at(pos) == ' ' || at(pos) == '\t')
		pos++;
	if (at(pos) == '+' || at(pos) == '-')
	{
		r.negative = at(pos) == '-';
		pos++;
	}

	size_t matched;
	if (detail::wordAt(at, pos, "inf", &matched))
	{
		r.kind = Scan::Infinity;
		r.moved = true;
		r.end = pos + 3;
		r.validPrefix = at(pos + 3) == 0;
		return r;
	}
	if (detail::wordAt(at, pos, "nan", &matched))
	{
		size_t start = pos + 3;
		size_t end = start;
		unsigned code = 0;
		if (at(start) == '(')
		{
			size_t p = start + 1;
			unsigned value = 0;
			while (isDigit(at(p)))
				value = value * 10 + (unsigned) (at(p++) - '0');
			if (at(p) == ')')
			{
				code = value & 0xFF;
				end = p + 1;
			}
			else
				validPrefix = at(p) == 0;   // "nan(" and "nan(12": more may follow
		}
		r.kind = Scan::NaN;
		r.nanCode = code;
		r.moved = true;
		r.end = end;
		r.validPrefix = end == start ? (at(start) == 0 || validPrefix) : at(end) == 0;
		return r;
	}

	// the number: digits with a point, then an exponent
	String digits;
	long pointExp = 0;
	size_t p = pos;
	bool any = false, seenPoint = false;
	for (; at(p); p++)
	{
		unsigned char c = at(p);
		if (isDigit(c))
		{
			any = true;
			digits += (char) c;
			if (seenPoint)
				pointExp--;
		}
		else if (c == '.' && !seenPoint)
			seenPoint = true;
		else
			break;
	}
	if (!any)
	{
		// a prefix of a longer valid string: nothing, a lone point, or the start of "inf" or "nan"
		size_t m;
		bool prefix = at(pos) == 0 || (at(pos) == '.' && at(pos + 1) == 0);
		if (!prefix)
		{
			detail::wordAt(at, pos, "inf", &m);
			prefix = m > 0 && at(pos + m) == 0;
		}
		if (!prefix)
		{
			detail::wordAt(at, pos, "nan", &m);
			prefix = m > 0 && at(pos + m) == 0;
		}
		r.kind = Scan::Invalid;
		r.validPrefix = prefix;
		return r;
	}

	long exponent = 0;
	size_t numberEnd = p;
	if (at(p) == 'e' || at(p) == 'E')
	{
		size_t q = p + 1;
		bool expNegative = false;
		if (at(q) == '+' || at(q) == '-')
			expNegative = at(q++) == '-';
		if (isDigit(at(q)))
		{
			while (isDigit(at(q)))
			{
				if (exponent < 100000)
					exponent = exponent * 10 + (at(q) - '0');
				q++;
			}
			if (expNegative)
				exponent = -exponent;
			numberEnd = q;
		}
	}

	// the digits without the zeros in front and at the end
	size_t first = digits.find_first_not_of('0');
	long exp10 = pointExp + exponent;
	if (first == String::npos)
	{
		digits = "0";
		exp10 = 0;
	}
	else
	{
		digits.erase(0, first);
		size_t last = digits.find_last_not_of('0');
		exp10 += (long) (digits.size() - 1 - last);
		digits.erase(last + 1);
	}

	r.kind = Scan::Number;
	r.digits = digits;
	r.exp10 = exp10;
	r.moved = true;
	r.end = numberEnd;
	// valid prefix: the string ended, or only the start of an exponent follows
	r.validPrefix = at(numberEnd) == 0
		|| ((at(numberEnd) == 'e' || at(numberEnd) == 'E')
			&& (at(numberEnd + 1) == 0 || ((at(numberEnd + 1) == '+' || at(numberEnd + 1) == '-') && at(numberEnd + 2) == 0)));
	return r;
}

// ---- The formatter

// The floating style: sign (a minus or a space), the first digit, a point and the other digits, and e with the power of ten of
// the first digit; the digits are padded with zeros up to the count asked for but never cut, and `maxCount` limits the count.
inline String formatFloat(bool negative, const String& digits, long exp10, long wanted, long maxCount)
{
	long length = (long) digits.size();
	long count = std::min<long>(std::max<long>(length, std::max<long>(0, wanted)), maxCount);
	String padded = digits;
	padded.resize((size_t) count, '0');
	String out = negative ? "-" : " ";
	out += padded.substr(0, 1);
	if (count > 1)
		out += "." + padded.substr(1);
	char tail[16];
	snprintf(tail, sizeof tail, "e%c%ld", exp10 + length - 1 < 0 ? '-' : '+', std::labs(exp10 + length - 1));
	return out + tail;
}

// The fixed style: the digits with the point where the power of ten puts it, and at least the asked count of digits after it.
// False if the string needs more than maxChars characters (the point counts, the sign does not): the caller writes "?".
inline bool formatFixed(bool negative, const String& digits, long exp10, long wanted, size_t maxChars, String* out)
{
	const long length = (long) digits.size();
	const long fractionWanted = std::max<long>(0, wanted);
	String whole, fraction;

	if (fractionWanted > (long) maxChars || exp10 > (long) maxChars || -exp10 > (long) maxChars)
		return false;   // far more characters than fit: not worth building
	if (exp10 >= 0)
		whole = digits + String((size_t) exp10, '0');
	else if (length > -exp10)
	{
		whole = digits.substr(0, (size_t) (length + exp10));
		fraction = digits.substr((size_t) (length + exp10));
	}
	else
		fraction = String((size_t) (-exp10 - length), '0') + digits;
	if (fraction.size() < (size_t) fractionWanted)
		fraction += String((size_t) fractionWanted - fraction.size(), '0');

	if (std::max<size_t>(whole.size(), 1) + (fraction.empty() ? 0 : 1 + fraction.size()) > maxChars)
		return false;
	if (whole.empty() && !fraction.empty())
		whole = "0";
	*out = (negative ? "-" : "") + whole;
	if (!fraction.empty())
		*out += "." + fraction;
	return true;
}

}

#endif
