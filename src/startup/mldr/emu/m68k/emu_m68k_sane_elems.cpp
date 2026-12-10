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

// Engine-native SANE Elems68K (_Pack5, 0xA9EC): the elementary functions on Moira's software extended FPU, whose transcendental
// functions are evaluated with a 128-bit significand and rounded once (so not always correctly rounded, as the Numerics Manual
// allows). The special cases are the tables of chapter 8; the financial functions share their special cases with CarbonCore's
// fp.h (SaneFinancial.h).

#include "emu_m68k_sane_impl.h"
#include "SaneFinancial.h"

namespace m68k_sane
{
namespace
{
// Elems68K operation codes (Table E-23); the opword of the two- and three-address ones also has the high bits 0x8000 and 0xC000
constexpr uint8_t kLn = 0x00, kLog2 = 0x02, kLnP1 = 0x04, kLog2P1 = 0x06, kExp = 0x08, kExp2 = 0x0A, kExpM1 = 0x0C,
	kExp2M1 = 0x0E, kXpwrI = 0x10, kXpwrY = 0x12, kCompound = 0x14, kAnnuity = 0x16, kSin = 0x18, kCos = 0x1A, kTan = 0x1C,
	kAtan = 0x1E, kRandomX = 0x20;

// The operand addresses of a function: the exponentiations take two, the financial functions three. The dispatcher of the package
// selects by the low byte of the opword; the opwords of those functions also have the high bits $8000 and $C000 set, which do not
// matter here.
int ElemsArgs(uint8_t op)
{
	switch (op)
	{
		case kXpwrI: case kXpwrY: return 2;
		case kCompound: case kAnnuity: return 3;
		default: return 1;
	}
}

// ln 2 and log2 e, rounded to nearest in extended; pi/2
const MFloat80 kLn2 = MFloat80::fromBits(0x3FFEu, 0xB17217F7D1CF79ACULL);
const MFloat80 kLog2E = MFloat80::fromBits(0x3FFFu, 0xB8AA3B295C17F0BCULL);
const MFloat80 kHalfPi = MFloat80::fromBits(0x3FFFu, 0xC90FDAA22168C235ULL);

MFloat80 Quieted(FpuEnv& env, const MFloat80& x)
{
	if (x.isSignalingNaN())
		env.raiseFlags(FloatFlags::INVALID);
	return MFloat80::fromBits(x.signExp(), x.mantissa() | (1ULL << 62));
}

// Whether a finite number is a whole number, and if so whether it is odd
bool IsIntegral(const MFloat80& x, bool* odd)
{
	FpuEnv probe;
	probe.setRoundingMode(RoundingMode::ZERO);
	probe.setPrecision(Precision::EXTENDED);
	probe.clearFlags();
	const bool whole = probe.eq(probe.roundToInt(x), x);
	if (whole && odd)
	{
		// odd if |x| < 2^64 and its unit digit is 1
		const int32_t e = static_cast<int32_t>(x.biasedExponent()) - MFloat80::bias;
		*odd = e >= 0 && e < 64 && ((x.mantissa() >> (63 - e)) & 1) != 0;
	}
	return whole;
}

// ---- Integer powers on a 128-bit significand, so that the repeated squaring loses nothing visible in the 64-bit result

struct Wide
{
	bool neg = false;
	int32_t exp = 0;          // the value is sig / 2^127 * 2^exp, the top bit of sig set
	unsigned __int128 sig = 0;
};

Wide WideOf(const MFloat80& x)
{
	Wide w;
	w.neg = x.sign();
	const uint64_t man = x.mantissa();
	const int lz = __builtin_clzll(man);
	w.sig = static_cast<unsigned __int128>(man << lz) << 64;
	w.exp = static_cast<int32_t>(std::max<uint16_t>(x.biasedExponent(), 1)) - MFloat80::bias - lz;
	return w;
}

Wide WideMul(const Wide& a, const Wide& b)
{
	const uint64_t a1 = static_cast<uint64_t>(a.sig >> 64), a0 = static_cast<uint64_t>(a.sig);
	const uint64_t b1 = static_cast<uint64_t>(b.sig >> 64), b0 = static_cast<uint64_t>(b.sig);
	const unsigned __int128 p11 = static_cast<unsigned __int128>(a1) * b1, p10 = static_cast<unsigned __int128>(a1) * b0;
	const unsigned __int128 p01 = static_cast<unsigned __int128>(a0) * b1, p00 = static_cast<unsigned __int128>(a0) * b0;
	const unsigned __int128 mid = (p00 >> 64) + static_cast<uint64_t>(p10) + static_cast<uint64_t>(p01);
	Wide r;
	r.neg = a.neg != b.neg;
	r.sig = p11 + (p10 >> 64) + (p01 >> 64) + (mid >> 64);
	r.exp = a.exp + b.exp;
	if (r.sig >> 127)
		r.exp += 1;
	else
		r.sig <<= 1;
	return r;
}

MFloat80 Pack(FpuEnv& env, const Wide& w)
{
	return env.roundPack(w.neg, w.exp + MFloat80::bias, static_cast<uint64_t>(w.sig >> 64), static_cast<uint64_t>(w.sig));
}

// x to the power n (n > 0) by repeated squaring, rounded once
MFloat80 WidePower(FpuEnv& env, const MFloat80& x, uint32_t n)
{
	Wide result = WideOf(MFloat80::one());
	Wide base = WideOf(x);
	for (; n; n >>= 1)
	{
		if (n & 1)
			result = WideMul(result, base);
		if (n > 1)
			base = WideMul(base, base);
	}
	return Pack(env, result);
}

MFloat80 PowerInt(FpuEnv& env, const MFloat80& x, int32_t n)
{
	if (x.isNaN())
		return Quieted(env, x);
	if (n == 0)
		return MFloat80::one();
	const bool odd = (n & 1) != 0;
	if (IsZero(x) || x.isInfinite())
	{
		const bool negative = x.sign() && odd;
		if (n > 0)
			return IsZero(x) ? MFloat80::zero(negative) : MFloat80::infinity(negative);
		if (IsZero(x))
		{
			env.raiseFlags(FloatFlags::DIV_BY_ZERO);
			return MFloat80::infinity(negative);
		}
		return MFloat80::zero(negative);
	}
	const uint32_t magnitude = static_cast<uint32_t>(n < 0 ? -static_cast<int64_t>(n) : n);
	const MFloat80 p = WidePower(env, x, magnitude);
	return n > 0 ? p : env.div(MFloat80::one(), p);
}

// ---- The numeric type of the shared financial special cases

struct ElemsNum
{
	FpuEnv& env;

	bool isNaN(const MFloat80& x) const { return x.isNaN(); }
	bool isInf(const MFloat80& x) const { return x.isInfinite(); }
	bool isZero(const MFloat80& x) const { return IsZero(x); }
	bool less(const MFloat80& x, const MFloat80& y) const { return env.lt(x, y); }
	bool equal(const MFloat80& x, const MFloat80& y) const { return env.eq(x, y); }
	MFloat80 integer(int i) const { return MFloat80::fromInt(i); }
	MFloat80 infinity(bool negative) const { return MFloat80::infinity(negative); }
	MFloat80 firstNaN(const MFloat80& r, const MFloat80& n) const { return Quieted(env, r.isNaN() ? r : n); }
	MFloat80 reciprocal(const MFloat80& r) const { return env.div(MFloat80::one(), r); }
	MFloat80 invalid() const
	{
		env.raiseFlags(FloatFlags::INVALID);
		return SaneNaN(kNanFinan);
	}
	MFloat80 divideByZero() const
	{
		env.raiseFlags(FloatFlags::DIV_BY_ZERO);
		return MFloat80::infinity(false);
	}
	// (1 + r)^n as exp(n * ln(1 + r)) without rounding 1 + r first
	MFloat80 compoundValue(const MFloat80& r, const MFloat80& n) const { return env.etox(env.mul(n, env.lognp1(r))); }
	// (1 - (1 + r)^-n) / r as -expm1(-n * ln(1 + r)) / r
	MFloat80 annuityValue(const MFloat80& r, const MFloat80& n) const
	{
		const MFloat80 x = env.mul(-n, env.lognp1(r));
		return env.div(-env.etoxm1(x), r);
	}
};

MFloat80 Random(FpuEnv& env, const MFloat80& x)
{
	if (x.isNaN())
		return Quieted(env, x);
	if (!x.isFinite())
	{
		env.raiseFlags(FloatFlags::INVALID);
		return SaneNaN(kNanPower);
	}
	// x := (7^5 * x) mod (2^31 - 1), exactly for the whole seeds in 1 .. 2^31 - 2; other seeds are unspecified
	const MFloat80 modulus = MFloat80::fromInt(sane_financial::kRandomModulus);
	const MFloat80 product = env.mul(MFloat80::fromInt(sane_financial::kRandomMultiplier), x);
	FpuEnv trunc;
	trunc.setRoundingMode(RoundingMode::ZERO);
	trunc.setPrecision(Precision::EXTENDED);
	trunc.clearFlags();
	const MFloat80 q = trunc.roundToInt(trunc.div(product, modulus));
	return trunc.sub(product, trunc.mul(q, modulus));
}

// The result of a function whose argument may be a NaN: a NaN argument is the result, and a NaN that the function made is
// the NaN of its code
MFloat80 Resolve(FpuEnv& env, const MFloat80& arg, const MFloat80& res, uint8_t code)
{
	if (arg.isNaN())
		return Quieted(env, arg);
	if (res.isNaN())
		return SaneNaN(code);
	return res;
}
} // namespace
} // namespace m68k_sane

bool m68k_sane_pack5(const M68kSaneIO& io, uint32_t& pc, uint32_t& sp, uint8_t& ccr, uint32_t& d0)
{
	using namespace m68k_sane;

	const uint16_t opword = io.read16(io.ctx, sp + 4);
	if ((opword & 0x3F00u) != 0)
		return false;   // the operand format bits of FP68K mean nothing here
	const uint8_t op = static_cast<uint8_t>(opword & 0xFFu);
	const int nargs = ElemsArgs(op);
	const uint16_t env_word = io.read16(io.ctx, kEnvAddr);
	FpuEnv env;
	if (!ConfigureEnv(env_word, env))
		return false;

	Call c { io, pc, sp, ccr, d0, kPackElems, io.read32(io.ctx, sp), opword, env_word, nargs };
	const uint32_t dst_addr = io.read32(io.ctx, sp + 6);
	const MFloat80 x = ReadExt(io, dst_addr);
	MFloat80 res;

	if (nargs == 1)
	{
		switch (op)
		{
			case kLn:
			case kLog2:
			case kLnP1:
			case kLog2P1:
			{
				if (x.isNaN())
				{
					res = x;
				}
				else if (op == kLn)
					res = env.logn(x);
				else if (op == kLog2)
					res = env.log2(x);
				else if (op == kLnP1)
					res = env.lognp1(x);
				else
				{
					// log2(1 + x): exact when 1 + x is a power of two and representable, else ln(1 + x) / ln 2
					const uint8_t before = env.flags();
					const MFloat80 y = env.add(MFloat80::one(), x);
					const bool exactSum = (env.flags() & FloatFlags::INEXACT) == (before & FloatFlags::INEXACT);
					if (exactSum && !y.isNaN() && y.sign() == false && !IsZero(y) && !y.isInfinite())
						res = env.log2(y);
					else
						res = env.mul(env.lognp1(x), kLog2E);
				}
				res = Resolve(env, x, res, kNanLog);
				break;
			}
			case kExp:
			case kExp2:
			case kExpM1:
			case kExp2M1:
			{
				if (x.isNaN())
					res = x;
				else if (op == kExp)
					res = env.etox(x);
				else if (op == kExp2)
					res = env.twotox(x);
				else if (op == kExpM1)
					res = env.etoxm1(x);
				else if (x.isInfinite())
					res = x.sign() ? MFloat80::fromInt(-1) : x;
				else if (env.lt(x.abs(), MFloat80::fromBits(0x3FFEu, 0x8000000000000000ULL)))
					res = env.etoxm1(env.mul(x, kLn2));
				else
					res = env.sub(env.twotox(x), MFloat80::one());
				res = Resolve(env, x, res, kNanPower);
				break;
			}
			case kSin:
			case kCos:
			case kTan:
			case kAtan:
			{
				const uint8_t code = op == kAtan ? kNanInvTrig : kNanTrig;
				if (x.isNaN())
					res = x;
				else if (op == kTan && env.eq(x.abs(), kHalfPi))
					res = MFloat80::infinity(x.sign());
				else if (op == kSin)
					res = env.sin(x);
				else if (op == kCos)
					res = env.cos(x);
				else if (op == kTan)
					res = env.tan(x);
				else
					res = env.atan(x);
				res = Resolve(env, x, res, code);
				break;
			}
			case kRandomX:
				res = Random(env, x);
				break;
			default:
				return false;
		}
		WriteExt(io, dst_addr, res);
	}
	else if (nargs == 2 && (op == kXpwrI || op == kXpwrY))
	{
		const uint32_t src_addr = io.read32(io.ctx, sp + 10);
		if (op == kXpwrI)
		{
			res = PowerInt(env, x, static_cast<int16_t>(io.read16(io.ctx, src_addr)));
		}
		else
		{
			const MFloat80 y = ReadExt(io, src_addr);
			bool odd = false;
			if (x.isNaN() || y.isNaN())
				res = Quieted(env, x.isNaN() ? x : y);
			else if (IsZero(y))
			{
				// x to the 0 is 1, except for 0 and an infinity
				if (IsZero(x) || x.isInfinite())
				{
					env.raiseFlags(FloatFlags::INVALID);
					res = SaneNaN(kNanPower);
				}
				else
					res = MFloat80::one();
			}
			else if (y.isInfinite() && env.eq(x.abs(), MFloat80::one()))
			{
				env.raiseFlags(FloatFlags::INVALID);
				res = SaneNaN(kNanPower);
			}
			else if (!y.isInfinite() && IsIntegral(y, &odd) && y.abs().exponent() < 15)
			{
				res = PowerInt(env, x, static_cast<int32_t>(env.toInt32(y)));
			}
			else if (x.sign() && !IsZero(x))
			{
				// a negative base has a result only for a whole exponent: an infinite one is even
				const bool whole = y.isInfinite() || IsIntegral(y, &odd);
				if (!whole)
				{
					env.raiseFlags(FloatFlags::INVALID);
					res = SaneNaN(kNanPower);
				}
				else
				{
					const MFloat80 m = env.twotox(env.mul(y, env.log2(x.abs())));
					res = odd ? -m : m;
				}
			}
			else if (IsZero(x))
			{
				const bool neg = x.sign() && IsIntegral(y, &odd) && odd;
				if (y.sign())
				{
					env.raiseFlags(FloatFlags::DIV_BY_ZERO);
					res = MFloat80::infinity(neg);
				}
				else
					res = MFloat80::zero(neg);
			}
			else
			{
				res = env.twotox(env.mul(y, env.log2(x)));
			}
			if (res.isNaN() && !x.isNaN() && !y.isNaN())
				res = SaneNaN(kNanPower);
		}
		WriteExt(io, dst_addr, res);
	}
	else if (nargs == 3 && (op == kCompound || op == kAnnuity))
	{
		// the rate is pushed first, then the number of periods, then the destination
		const MFloat80 n = ReadExt(io, io.read32(io.ctx, sp + 10));
		const MFloat80 r = ReadExt(io, io.read32(io.ctx, sp + 14));
		ElemsNum num { env };
		res = op == kCompound ? sane_financial::compound(num, r, n) : sane_financial::annuity(num, r, n);
		if (res.isNaN() && !r.isNaN() && !n.isNaN())
			res = SaneNaN(kNanFinan);
		WriteExt(io, dst_addr, res);
	}
	else
	{
		return false;
	}

	const uint16_t raised = MapRaisedFlags(env.flags());
	return Complete(c, static_cast<uint16_t>(env_word | raised), raised, ccr, d0);
}
