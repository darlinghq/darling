/*
This file is part of Darling.

Copyright (C) 2026 Darling contributors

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

// The decimal conversions of FP68K (FX2DEC and FDEC2X) and DecStr68K (the scanners and the formatter) on the decimal arithmetic that
// CarbonCore's fp.h shares (SaneDecimal.h). The decimal record of the 68k packages is 25 bytes: the sign in the high byte of
// a word (0 plus, 1 minus), the exponent word, and the significant digits as a Pascal string of at most 20 digits; the
// decform is the style in the high byte of a word (0 floating, 1 fixed) and the digit count.

#include <algorithm>
#include <string>
#include <vector>

#include "emu_m68k_sane_impl.h"

namespace m68k_sane
{
namespace
{
constexpr size_t kSigDigLen = 20;      // the digits of a record
constexpr size_t kMaxDigits = 19;      // FP68K returns at most 19 significant digits (Chapter 21)
constexpr size_t kDecStrLen = 80;      // the longest string of the formatter

struct Decimal
{
	bool negative = false;
	int16_t exp = 0;
	sane_decimal::String sig;
};

Decimal ReadDecimal(const M68kSaneIO& io, uint32_t addr)
{
	Decimal d;
	d.negative = io.read8(io.ctx, addr) != 0;
	d.exp = static_cast<int16_t>(io.read16(io.ctx, addr + 2));
	const uint32_t length = std::min<uint32_t>(io.read8(io.ctx, addr + 4), kSigDigLen);
	for (uint32_t i = 0; i < length; i++)
		d.sig += static_cast<char>(io.read8(io.ctx, addr + 5 + i));
	return d;
}

void WriteDecimal(const M68kSaneIO& io, uint32_t addr, bool negative, long exp, const sane_decimal::String& sig)
{
	io.write8(io.ctx, addr, negative ? 1 : 0);
	io.write8(io.ctx, addr + 1, 0);
	io.write16(io.ctx, addr + 2, static_cast<uint16_t>(static_cast<int16_t>(std::max<long>(INT16_MIN, std::min<long>(INT16_MAX, exp)))));
	const size_t length = std::min<size_t>(sig.size(), kSigDigLen);
	io.write8(io.ctx, addr + 4, static_cast<uint8_t>(length));
	for (size_t i = 0; i < length; i++)
		io.write8(io.ctx, addr + 5 + static_cast<uint32_t>(i), static_cast<uint8_t>(sig[i]));
}

sane_decimal::String Hex(uint64_t v, int digits)
{
	char text[24];
	snprintf(text, sizeof text, "%0*llX", digits, static_cast<unsigned long long>(v));
	return text;
}

// The digits and power of ten of a number's exact decimal value are compared without the zeros at the end
bool SameValue(sane_decimal::String a, long ea, sane_decimal::String b, long eb)
{
	while (a.size() > 1 && a.back() == '0')
	{
		a.pop_back();
		ea++;
	}
	while (b.size() > 1 && b.back() == '0')
	{
		b.pop_back();
		eb++;
	}
	return a == b && ea == eb;
}

// ---- Unsigned numbers of any size for the decimal to binary conversion: base 2^32, least significant first

class Big
{
public:
	explicit Big(uint64_t v)
	{
		while (v)
		{
			w.push_back(static_cast<uint32_t>(v));
			v >>= 32;
		}
	}

	void MulSmall(uint32_t m)
	{
		uint64_t carry = 0;
		for (uint32_t& limb : w)
		{
			const uint64_t p = static_cast<uint64_t>(limb) * m + carry;
			limb = static_cast<uint32_t>(p);
			carry = p >> 32;
		}
		if (carry)
			w.push_back(static_cast<uint32_t>(carry));
	}

	void MulPow10(unsigned n)
	{
		for (; n >= 9; n -= 9)
			MulSmall(1000000000u);
		uint32_t rest = 1;
		while (n-- > 0)
			rest *= 10;
		MulSmall(rest);
	}

	Big Shifted(unsigned n) const
	{
		Big r(0);
		if (w.empty())
			return r;
		r.w.assign(n / 32, 0);
		const unsigned bits = n % 32;
		uint32_t carry = 0;
		for (uint32_t limb : w)
		{
			r.w.push_back(bits ? (limb << bits) | carry : limb);
			carry = bits ? limb >> (32 - bits) : 0;
		}
		if (carry)
			r.w.push_back(carry);
		return r;
	}

	unsigned BitLength() const
	{
		return w.empty() ? 0 : static_cast<unsigned>(w.size() - 1) * 32 + (32 - static_cast<unsigned>(__builtin_clz(w.back())));
	}

	bool Bit(unsigned i) const { return i / 32 < w.size() && ((w[i / 32] >> (i % 32)) & 1) != 0; }

	int Compare(const Big& o) const
	{
		if (w.size() != o.w.size())
			return w.size() < o.w.size() ? -1 : 1;
		for (size_t i = w.size(); i-- > 0;)
			if (w[i] != o.w[i])
				return w[i] < o.w[i] ? -1 : 1;
		return 0;
	}

	// this -= o, with o not above this
	void Sub(const Big& o)
	{
		int64_t borrow = 0;
		for (size_t i = 0; i < w.size(); i++)
		{
			int64_t v = static_cast<int64_t>(w[i]) - borrow - (i < o.w.size() ? o.w[i] : 0);
			borrow = v < 0 ? 1 : 0;
			w[i] = static_cast<uint32_t>(v);
		}
		while (!w.empty() && w.back() == 0)
			w.pop_back();
	}

	bool IsZero() const { return w.empty(); }

	// whether a bit below position `n` is set
	bool AnyBelow(unsigned n) const
	{
		for (unsigned i = 0; i < n && i / 32 < w.size(); i += 32)
		{
			const uint32_t mask = n - i >= 32 ? 0xFFFFFFFFu : ((1u << (n - i)) - 1);
			if (w[i / 32] & mask)
				return true;
		}
		return false;
	}

	std::vector<uint32_t> w;
};
} // namespace

// The exact decimal digits of an extended number are those of mantissa * 2^(e - 16383 - 63); the digit string is then rounded as
// the decform asks (the shared arithmetic of CarbonCore's num2dec).
bool BinaryToDecimal(const M68kSaneIO& io, const MFloat80& x, uint32_t dec_addr, uint32_t form_addr, RoundingMode mode)
{
	const bool fixed = io.read8(io.ctx, form_addr) != 0;
	const long count = static_cast<int16_t>(io.read16(io.ctx, form_addr + 2));
	const bool negative = x.sign();

	if (x.isNaN())
	{
		WriteDecimal(io, dec_addr, negative, 0, "N" + Hex(x.mantissa(), 16));
		return false;
	}
	if (x.isInfinite())
	{
		WriteDecimal(io, dec_addr, negative, 0, "I");
		return false;
	}
	if (IsZero(x))
	{
		WriteDecimal(io, dec_addr, negative, 0, "0");
		return false;
	}

	sane_decimal::String exact;
	long exp10;
	sane_decimal::exactDecimalOf(x.mantissa(), static_cast<int>(x.biasedExponent()) - MFloat80::bias - 63, &exact, &exp10);
	// upward and downward go away from zero or toward it, as the number is negative or positive
	sane_decimal::Rounding rounding = sane_decimal::Rounding::Nearest;
	if (mode == RoundingMode::ZERO || (mode == RoundingMode::UP && negative) || (mode == RoundingMode::DOWN && !negative))
		rounding = sane_decimal::Rounding::TowardZero;
	else if (mode != RoundingMode::NEAREST)
		rounding = sane_decimal::Rounding::AwayFromZero;
	const sane_decimal::Digits r = sane_decimal::finiteDigits(fixed, count, kMaxDigits, exact, exp10, rounding);
	if (r.tooBig)
	{
		WriteDecimal(io, dec_addr, negative, 0, "?");
		return true;
	}
	WriteDecimal(io, dec_addr, negative, r.exp10, r.digits);
	return !SameValue(exact, exp10, r.digits, r.exp10);
}

namespace
{
// The value of the digits N (at most 20 digits, a nonzero 20th only a sticky bit for the rounding) times 10^exp10,
// rounded by env.
MFloat80 DigitsToBinary(FpuEnv& env, bool negative, const sane_decimal::String& digits, long exp10, bool sticky)
{
	uint64_t lead = 0;
	for (char c : digits)
		lead = lead * 10 + static_cast<uint64_t>(c - '0');
	// a power of ten beyond the extended range overflows or underflows whatever the digits are
	const long magnitude = exp10 + static_cast<long>(digits.size());
	if (magnitude > 5200)
		return env.roundPack(negative, 0x9000, 1ULL << 63, 0);
	if (magnitude < -5200)
		return env.roundPack(negative, -0x9000, 1ULL << 63, 1);

	Big n(lead);
	unsigned __int128 q = 0;      // the 128 most significant bits of the value, the top one set
	bool rest = sticky;           // bits of the value below them
	int32_t biased;
	if (exp10 >= 0)
	{
		n.MulPow10(static_cast<unsigned>(exp10));
		const unsigned length = n.BitLength();
		for (unsigned i = 0; i < 128; i++)
			q = (q << 1) | (length > i && n.Bit(length - 1 - i) ? 1 : 0);
		rest = rest || (length > 128 && n.AnyBelow(length - 128));
		biased = static_cast<int32_t>(length) - 1 + MFloat80::bias;
	}
	else
	{
		// the quotient of the digits (scaled by 2^shift, so that it has 127 or 128 bits) and 10^-exp10, a bit at a time
		Big p(1);
		p.MulPow10(static_cast<unsigned>(-exp10));
		const unsigned shift = p.BitLength() + 127 - n.BitLength();
		Big r = n.Shifted(shift);
		for (int k = 127; k >= 0; k--)
		{
			const Big t = p.Shifted(static_cast<unsigned>(k));
			if (r.Compare(t) >= 0)
			{
				r.Sub(t);
				q |= static_cast<unsigned __int128>(1) << k;
			}
		}
		rest = rest || !r.IsZero();
		const uint64_t hi = static_cast<uint64_t>(q >> 64);
		const int lz = hi ? __builtin_clzll(hi) : 64 + __builtin_clzll(static_cast<uint64_t>(q));
		q <<= lz;
		biased = 127 - lz - static_cast<int32_t>(shift) + MFloat80::bias;
	}
	const uint64_t sig = static_cast<uint64_t>(q >> 64);
	uint64_t extra = static_cast<uint64_t>(q);
	if (rest)
		extra |= 1;
	return env.roundPack(negative, biased, sig, extra);
}
} // namespace

// A decimal record as a value: the digits N (19 of them, a 20th only for the rounding) times 10 to the record's exponent. The
// record of a zero (first digit 0), an infinity (I) or a NaN (N and the hexadecimal digits of its significand) is converted
// as such (Chapter 3).
MFloat80 DecimalToBinary(const M68kSaneIO& io, FpuEnv& env, uint32_t dec_addr)
{
	const Decimal d = ReadDecimal(io, dec_addr);
	const MFloat80 zero = MFloat80::zero(d.negative);
	const uint16_t sign = d.negative ? 0x8000u : 0u;

	if (d.sig.empty())
		return zero;
	if (d.sig[0] == '0')
		return zero;
	if (d.sig[0] == 'I')
		return MFloat80::infinity(d.negative);
	if (d.sig[0] == 'N')
	{
		// fewer than four digits are right justified in the high 15 bits of the significand, four or more left justified; none,
		// or only zeros, make the code NANZERO
		uint64_t value = 0;
		int count = 0;
		for (size_t i = 1; i < d.sig.size() && count < 16; i++)
		{
			const char c = d.sig[i];
			const int digit = c >= '0' && c <= '9' ? c - '0' : c >= 'A' && c <= 'F' ? c - 'A' + 10 : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
			if (digit < 0)
				break;
			value = (value << 4) | static_cast<uint64_t>(digit);
			count++;
		}
		uint64_t man;
		if (value == 0)
			man = SaneNaN(kNanZero).mantissa();
		else if (count < 4)
			man = value << 48;
		else
			man = value << (64 - 4 * count);
		return MFloat80::fromBits(static_cast<uint16_t>(0x7FFFu | sign), man | (3ULL << 62));
	}

	sane_decimal::String digits;
	for (char c : d.sig)
	{
		if (c < '0' || c > '9')
			break;
		digits += c;
	}
	if (digits.empty())
	{
		// not a record that Chapter 3 defines
		env.raiseFlags(FloatFlags::INVALID);
		return MFloat80::fromBits(static_cast<uint16_t>(0x7FFFu | sign), SaneNaN(kNanAscBin).mantissa());
	}
	const bool sticky = digits.size() > kMaxDigits && digits[kMaxDigits] != '0';
	if (digits.size() > kMaxDigits)
		digits.resize(kMaxDigits);
	const size_t first = digits.find_first_not_of('0');
	if (first == sane_decimal::String::npos)
		return zero;
	return DigitsToBinary(env, d.negative, digits.substr(first), d.exp, sticky);
}

namespace
{
// ---- DecStr68K

constexpr uint8_t kOpCStr2Dec = 0x04u;
constexpr uint8_t kOpPStr2Dec = 0x02u;
constexpr uint8_t kOpDec2Str = 0x03u;

// FPSTR2DEC and FCSTR2DEC: scan the text at the string address from the index, giving the decimal record and the valid-prefix flag
void Scan(Call& c, bool pascal)
{
	const M68kSaneIO& io = c.io;
	const uint32_t valid_addr = c.Arg(0), dec_addr = c.Arg(1), index_addr = c.Arg(2), str_addr = c.Arg(3);
	const long index = static_cast<int16_t>(io.read16(io.ctx, index_addr));

	// The characters of the text; the end of it reads as a zero. A C string ends at its zero byte, which is never read past.
	const size_t length = pascal ? io.read8(io.ctx, str_addr) : 0;
	size_t end_at = static_cast<size_t>(-1);
	auto at = [&](size_t i) -> unsigned char {
		if (pascal)
			return i < length ? io.read8(io.ctx, str_addr + 1 + static_cast<uint32_t>(i)) : 0;
		if (i >= end_at)
			return 0;
		const uint8_t ch = io.read8(io.ctx, str_addr + static_cast<uint32_t>(i));
		if (ch == 0)
			end_at = i;
		return ch;
	};
	const size_t start = static_cast<size_t>(std::max<long>(0, pascal ? index - 1 : index));
	const sane_decimal::Scan r = sane_decimal::scanDecimal(at, start);

	sane_decimal::String sig;
	long exp = 0;
	switch (r.kind)
	{
		case sane_decimal::Scan::Invalid:
			sig = "N" + Hex(0x4000u | kNanAscBin, 4);
			break;
		case sane_decimal::Scan::Infinity:
			sig = "I";
			break;
		case sane_decimal::Scan::NaN:
			sig = "N" + Hex(0x4000u | r.nanCode, 4);
			break;
		case sane_decimal::Scan::Number:
			sig = r.digits;
			exp = r.exp10;
			// more digits than the record's 19: the first 19, then a 1 if any of the others is not zero (Chapter 21)
			if (sig.size() > kMaxDigits)
			{
				const bool rest = sig.find_first_not_of('0', kMaxDigits) != sane_decimal::String::npos;
				exp += static_cast<long>(sig.size() - kMaxDigits);
				sig.resize(kMaxDigits);
				if (rest)
					sig += '1';
			}
			break;
	}
	WriteDecimal(io, dec_addr, r.negative, exp, sig);
	if (r.moved)
		io.write16(io.ctx, index_addr, static_cast<uint16_t>(pascal ? r.end + 1 : r.end));
	io.write8(io.ctx, valid_addr, r.validPrefix ? 1 : 0);
}

// FDEC2STR: format the decimal record as the decform asks, into the Pascal string
void Format(Call& c)
{
	const M68kSaneIO& io = c.io;
	const uint32_t str_addr = c.Arg(0), dec_addr = c.Arg(1), form_addr = c.Arg(2);
	const bool fixed = io.read8(io.ctx, form_addr) != 0;
	const long wanted = static_cast<int16_t>(io.read16(io.ctx, form_addr + 2));
	const Decimal d = ReadDecimal(io, dec_addr);
	sane_decimal::String out;

	if (!d.sig.empty() && (d.sig[0] == 'I' || d.sig[0] == 'N'))
	{
		out = d.negative ? "-" : (fixed ? "" : " ");
		if (d.sig[0] == 'I')
			out += "INF";
		else
		{
			// the NaN code is the third and fourth hexadecimal digit, or the whole number if there are fewer than four
			sane_decimal::String hex;
			for (size_t i = 1; i < d.sig.size() && hex.size() < 16; i++)
			{
				const char ch = d.sig[i];
				if (!((ch >= '0' && ch <= '9') || (ch >= 'A' && ch <= 'F') || (ch >= 'a' && ch <= 'f')))
					break;
				hex += ch;
			}
			unsigned code = 0;
			if (hex.size() >= 4)
				code = static_cast<unsigned>(strtoul(hex.substr(2, 2).c_str(), nullptr, 16));
			else if (!hex.empty())
				code = static_cast<unsigned>(strtoul(hex.c_str(), nullptr, 16)) & 0xFF;
			char text[16];
			snprintf(text, sizeof text, "NAN(%03u)", code);
			out += text;
		}
	}
	else
	{
		sane_decimal::String digits;
		for (char ch : d.sig)
		{
			if (ch < '0' || ch > '9')
				break;
			digits += ch;
		}
		if (digits.empty())
			digits = "0";
		// a zero has no power of ten
		const long exp10 = digits == "0" ? 0 : d.exp;
		if (!fixed)
		{
			out = sane_decimal::formatFloat(d.negative, digits, exp10, wanted, kDecStrLen - 8);
		}
		else if (!sane_decimal::formatFixed(d.negative, digits, exp10, wanted, kDecStrLen, &out))
		{
			out = "?";
		}
	}
	const size_t length = std::min<size_t>(out.size(), kDecStrLen);
	io.write8(io.ctx, str_addr, static_cast<uint8_t>(length));
	for (size_t i = 0; i < length; i++)
		io.write8(io.ctx, str_addr + 1 + static_cast<uint32_t>(i), static_cast<uint8_t>(out[i]));
}
} // namespace

bool DecStrCall(Call& c)
{
	const uint8_t op = static_cast<uint8_t>(c.opword & 0xFFu);
	switch (op)
	{
		case kOpPStr2Dec:
		case kOpCStr2Dec:
			c.nargs = 4;
			Scan(c, op == kOpPStr2Dec);
			return true;
		case kOpDec2Str:
			c.nargs = 3;
			Format(c);
			return true;
		default:
			return false;
	}
}

} // namespace m68k_sane

bool m68k_sane_pack7(const M68kSaneIO& io, uint32_t& pc, uint32_t& sp, uint8_t& ccr, uint32_t& d0)
{
	using namespace m68k_sane;

	const uint16_t opword = io.read16(io.ctx, sp + 4);
	Call c { io, pc, sp, ccr, d0, kPackDecStr, io.read32(io.ctx, sp), opword, io.read16(io.ctx, kEnvAddr) };
	if (opword > 0xFFu || !DecStrCall(c))
		return false;
	// DecStr68K signals no exception and leaves the environment as it was
	return Complete(c, c.env_word, 0, ccr, d0);
}
