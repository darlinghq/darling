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

// Engine-native SANE FP68K (_Pack4, 0xA9EB): arithmetic, comparisons, conversions, classification, environment and halt
// control. Uses Moira's portable software FpuEnv/MFloat80/FpuFormats (MIT) so x86_64 and aarch64 hosts
// produce bit-identical IEEE 754 / SANE 80-bit extended results without host long double.
//
// Specification (rung 3, Apple Numerics Manual 2nd ed., 1988; rung 2, Multiversal SANE.yaml):
// - Table 2-7: 80-bit extended format (e=0..32766 with explicit integer bit I=1/0, e=32767 Inf/NaN)
// - Table 5-1: SANE quiet NaN codes (bits 55..48, bit 62 set)
// - Table 20-1: FCMP/FCPX CCR results (X, N, Z, V, C) and FREM D0.W 7-bit signed quotient
// - Table 22-1: MC68000 SANE environment word at 0x0A4A (rounding, sticky flags, halts)
// - Appendix E: the opwords; chapter 23: the halt mechanism

#include "emu_m68k_sane_impl.h"

#include <bit>
#include <cstdint>

namespace m68k_sane
{
bool ConfigureEnv(uint16_t env_word, FpuEnv& env)
{
	switch ((env_word & kEnvRndMask) >> 13)
	{
		case 0: env.setRoundingMode(RoundingMode::NEAREST); break;
		case 1: env.setRoundingMode(RoundingMode::UP); break;
		case 2: env.setRoundingMode(RoundingMode::DOWN); break;
		case 3: env.setRoundingMode(RoundingMode::ZERO); break;
	}
	switch ((env_word & kEnvPrecMask) >> 5)
	{
		case 0: env.setPrecision(Precision::EXTENDED); break;
		case 1: env.setPrecision(Precision::DOUBLE); break;
		case 2: env.setPrecision(Precision::SINGLE); break;
		default: return false; // 0x0060 is reserved in Table 22-1
	}
	env.setLimitsExponent(true);
	env.clearFlags();
	return true;
}

uint16_t MapRaisedFlags(uint8_t flags)
{
	uint16_t out = 0;
	if (flags & (FloatFlags::INVALID | FloatFlags::SIG_NAN))
		out |= kExcInvalid;
	// FP68K signals underflow only when the result is both tiny and inexact (Apple Numerics Manual Ch. 23).
	if ((flags & FloatFlags::UNFL) && (flags & FloatFlags::INEXACT))
		out |= kExcUnfl;
	if (flags & FloatFlags::OVFL)
		out |= kExcOvfl;
	if (flags & FloatFlags::DIV_BY_ZERO)
		out |= kExcDiv0;
	if (flags & FloatFlags::INEXACT)
		out |= kExcInexact;
	return out;
}

// The frame of a halt (Figure 23-1), from the top: the return address into the package (here the halt-return stub), the
// opword, the addresses of the destination and the two sources, the address of the MISC record, and the MISC record: the
// exceptions that halt, the pending CCR and the pending D0. Below it two words that only the engine reads, the package and
// the argument count, then the caller's own frame.
bool Complete(Call& c, uint16_t env_word_after, uint16_t raised, uint8_t ccr_out, uint32_t d0_out)
{
	const M68kSaneIO& io = c.io;
	io.write16(io.ctx, kEnvAddr, env_word_after);

	const uint16_t hit = static_cast<uint16_t>((raised >> 8) & env_word_after & kEnvHaltMask);
	const uint32_t vector = hit != 0 && io.halt_return != 0 ? io.read32(io.ctx, kHaltVectorAddr) : 0;
	if (vector != 0)
	{
		uint32_t s = c.sp;
		const uint32_t dst = c.nargs >= 1 ? c.Arg(0) : 0;
		const uint32_t src = c.nargs >= 2 ? c.Arg(1) : 0;
		const uint32_t src2 = c.nargs >= 3 ? c.Arg(2) : 0;
		s -= 4;
		io.write16(io.ctx, s, c.pack);
		io.write16(io.ctx, s + 2, static_cast<uint16_t>(c.nargs));
		s -= 8;
		io.write16(io.ctx, s, hit);
		io.write16(io.ctx, s + 2, ccr_out);
		io.write32(io.ctx, s + 4, d0_out);
		const uint32_t misc = s;
		s -= 4;
		io.write32(io.ctx, s, misc);
		s -= 4;
		io.write32(io.ctx, s, src2);
		s -= 4;
		io.write32(io.ctx, s, src);
		s -= 4;
		io.write32(io.ctx, s, dst);
		s -= 2;
		io.write16(io.ctx, s, c.opword);
		s -= 4;
		io.write32(io.ctx, s, io.halt_return);
		c.sp = s;
		c.pc = vector;
		return true;
	}

	c.ccr = ccr_out;
	c.d0 = d0_out;
	c.sp += 6u + 4u * static_cast<uint32_t>(c.nargs);
	c.pc = c.ret;
	return true;
}

namespace
{
MFloat80 PackExact(bool sign, int32_t exp, uint64_t sig)
{
	if (sig == 0)
		return MFloat80::zero(sign);
	const int lz = std::countl_zero(sig);
	sig <<= lz;
	exp -= lz;
	const uint16_t s = sign ? 0x8000u : 0u;
	if (exp >= 0)
		return MFloat80::fromBits(static_cast<uint16_t>(exp) | s, sig);
	return MFloat80::fromBits(s, -exp >= 64 ? 0 : (sig >> -exp));
}

MFloat80 CanonicalizeFinite(const MFloat80& x)
{
	if (IsZero(x))
		return MFloat80::zero(x.sign());
	return PackExact(x.sign(), static_cast<int32_t>(x.biasedExponent()), x.mantissa());
}

MFloat80 SaneRem(FpuEnv& env, const MFloat80& dst, const MFloat80& src, int16_t& quo7)
{
	quo7 = 0;
	if (dst.isNaN() || src.isNaN())
		return env.add(dst, src);
	if (dst.isInfinite() || IsZero(src))
	{
		env.raiseFlags(FloatFlags::INVALID);
		return SaneNaN(kNanRem);
	}
	if (IsZero(dst))
		return MFloat80::zero(dst.sign());
	if (src.isInfinite())
		return CanonicalizeFinite(dst);

	const int lz_x = std::countl_zero(dst.mantissa());
	const uint64_t sig_x = dst.mantissa() << lz_x;
	const int32_t exp_x = static_cast<int32_t>(dst.biasedExponent()) - lz_x;

	const int lz_y = std::countl_zero(src.mantissa());
	const uint64_t sig_y = src.mantissa() << lz_y;
	const int32_t exp_y = static_cast<int32_t>(src.biasedExponent()) - lz_y;

	const bool q_neg = dst.sign() != src.sign();
	bool rem_sign = dst.sign();
	int32_t rem_exp = exp_x;
	unsigned __int128 rem_r = 0;
	uint32_t q_mod = 0;

	if (exp_x >= exp_y)
	{
		const unsigned __int128 d = sig_y;
		unsigned __int128 r = sig_x;
		for (int32_t k = exp_x - exp_y; k >= 0; k--)
		{
			if (r >= d)
			{
				r -= d;
				if (k < 7)
					q_mod = (q_mod + (1u << k)) & 0x7Fu;
			}
			if (k > 0)
				r <<= 1;
		}
		rem_exp = exp_y;
		if ((r << 1) > d || ((r << 1) == d && (q_mod & 1u) != 0))
		{
			q_mod = (q_mod + 1u) & 0x7Fu;
			r = d - r;
			rem_sign = !dst.sign();
		}
		rem_r = r;
	}
	else if (exp_x == exp_y - 1 && sig_x > sig_y)
	{
		q_mod = 1u;
		rem_r = (static_cast<unsigned __int128>(sig_y) << 1) - sig_x;
		rem_sign = !dst.sign();
	}
	else
	{
		rem_r = sig_x;
	}

	quo7 = q_neg ? static_cast<int16_t>(-static_cast<int16_t>(q_mod)) : static_cast<int16_t>(q_mod);
	if (rem_r == 0)
		return MFloat80::zero(dst.sign());
	return PackExact(rem_sign, rem_exp, static_cast<uint64_t>(rem_r));
}

MFloat80 SaneLogb(FpuEnv& env, const MFloat80& x)
{
	if (x.isNaN())
		return env.add(x, x);
	if (x.isInfinite())
		return MFloat80::infinity(false);
	if (IsZero(x))
	{
		env.raiseFlags(FloatFlags::DIV_BY_ZERO);
		return MFloat80::infinity(true);
	}
	const int lz = std::countl_zero(x.mantissa());
	const int32_t exp = static_cast<int32_t>(x.biasedExponent()) - lz - MFloat80::bias;
	return MFloat80::fromInt(exp);
}

template <typename UInt, int Bits, UInt InfBits, UInt MinNormBits>
UInt NextIeee(FpuEnv& env, UInt raw_x, UInt raw_y)
{
	constexpr UInt kSignBit = UInt(1) << (Bits - 1);
	const UInt x_mag = raw_x & ~kSignBit;
	const UInt y_mag = raw_y & ~kSignBit;

	if (x_mag > InfBits || y_mag > InfBits)
	{
		auto decode = [&](UInt raw) {
			if constexpr (Bits == 32)
				return FpuFormats::fromSingle(env, raw);
			else
				return FpuFormats::fromDouble(env, raw);
		};
		const MFloat80 res = env.add(decode(raw_x), decode(raw_y));
		if constexpr (Bits == 32)
			return FpuFormats::toSingle(env, res);
		else
			return FpuFormats::toDouble(env, res);
	}
	if (raw_x == raw_y || (x_mag == 0 && y_mag == 0))
		return raw_x;
	if (x_mag == 0)
	{
		env.raiseFlags(FloatFlags::UNFL | FloatFlags::INEXACT);
		return (raw_y & kSignBit) | UInt(1);
	}

	const bool x_neg = (raw_x & kSignBit) != 0;
	const bool y_neg = (raw_y & kSignBit) != 0;
	const bool y_gt_x = (x_neg != y_neg) ? x_neg : (x_neg ? (x_mag > y_mag) : (x_mag < y_mag));
	const bool away = (y_gt_x != x_neg);

	UInt next_mag = away ? (x_mag + 1) : (x_mag - 1);
	if (away && next_mag == InfBits)
		env.raiseFlags(FloatFlags::OVFL | FloatFlags::INEXACT);
	else if (next_mag < MinNormBits)
		env.raiseFlags(FloatFlags::UNFL | FloatFlags::INEXACT);
	return (raw_x & kSignBit) | next_mag;
}

MFloat80 NextExtended(FpuEnv& env, const MFloat80& raw_x, const MFloat80& raw_y)
{
	if (raw_x.isNaN() || raw_y.isNaN())
		return env.add(raw_x, raw_y);
	if (env.eq(raw_x, raw_y))
		return raw_x;
	if (IsZero(raw_x))
	{
		env.raiseFlags(FloatFlags::UNFL | FloatFlags::INEXACT);
		return MFloat80::fromBits(raw_y.sign() ? 0x8000u : 0u, 1ULL);
	}
	if (raw_x.isInfinite())
		return MFloat80::fromBits((raw_x.sign() ? 0x8000u : 0u) | 0x7FFEu, 0xFFFFFFFFFFFFFFFFULL);

	const MFloat80 x = CanonicalizeFinite(raw_x);
	const bool away = (!x.sign() && env.lt(x, raw_y)) || (x.sign() && env.lt(raw_y, x));
	uint16_t exp = x.biasedExponent();
	uint64_t man = x.mantissa();
	const uint16_t s = x.sign() ? 0x8000u : 0u;

	if (away)
	{
		if (man < 0xFFFFFFFFFFFFFFFFULL)
		{
			man++;
		}
		else
		{
			exp++;
			if (exp == 0x7FFFu)
			{
				man = 0;
				env.raiseFlags(FloatFlags::OVFL | FloatFlags::INEXACT);
			}
			else
			{
				man = 0x8000000000000000ULL;
			}
		}
	}
	else if (exp == 0 || man > 0x8000000000000000ULL)
	{
		man--;
	}
	else
	{
		exp--;
		man = 0xFFFFFFFFFFFFFFFFULL;
	}

	if (exp == 0 && (man >> 63) == 0)
		env.raiseFlags(FloatFlags::UNFL | FloatFlags::INEXACT);
	return MFloat80::fromBits(s | exp, man);
}

// Pack4 operation codes (Appendix E, Tables E-11 to E-22).
constexpr uint8_t kOpAdd     = 0x00u;
constexpr uint8_t kOpSetEnv  = 0x01u;
constexpr uint8_t kOpSub     = 0x02u;
constexpr uint8_t kOpGetEnv  = 0x03u;
constexpr uint8_t kOpMul     = 0x04u;
constexpr uint8_t kOpSetHv   = 0x05u;
constexpr uint8_t kOpDiv     = 0x06u;
constexpr uint8_t kOpGetHv   = 0x07u;
constexpr uint8_t kOpCmp     = 0x08u;
constexpr uint8_t kOpDec2X   = 0x09u;
constexpr uint8_t kOpCpx     = 0x0Au;
constexpr uint8_t kOpX2Dec   = 0x0Bu;
constexpr uint8_t kOpRem     = 0x0Cu;
constexpr uint8_t kOpNeg     = 0x0Du;
constexpr uint8_t kOpZ2X     = 0x0Eu;
constexpr uint8_t kOpAbs     = 0x0Fu;
constexpr uint8_t kOpX2Z     = 0x10u;
constexpr uint8_t kOpCopySgn = 0x11u;
constexpr uint8_t kOpSqrt    = 0x12u;
constexpr uint8_t kOpNext    = 0x13u;
constexpr uint8_t kOpRint    = 0x14u;
constexpr uint8_t kOpSetXcp  = 0x15u;
constexpr uint8_t kOpTint    = 0x16u;
constexpr uint8_t kOpProcEntry = 0x17u;
constexpr uint8_t kOpScalb   = 0x18u;
constexpr uint8_t kOpProcExit = 0x19u;
constexpr uint8_t kOpLogb    = 0x1Au;
constexpr uint8_t kOpTestXcp = 0x1Bu;
constexpr uint8_t kOpClass   = 0x1Cu;

// The number of operand addresses an operation takes
int Pack4Args(uint8_t op)
{
	switch (op)
	{
		case kOpSetEnv: case kOpGetEnv: case kOpSetHv: case kOpGetHv: case kOpNeg: case kOpAbs: case kOpSqrt:
		case kOpRint: case kOpTint: case kOpLogb: case kOpSetXcp: case kOpProcEntry: case kOpProcExit: case kOpTestXcp:
			return 1;
		case kOpX2Dec:
			return 3;
		default:
			return 2;
	}
}

// 68000 CCR bits (X=4, N=3, Z=2, V=1, C=0) for SANE comparisons (Table 20-1).
constexpr uint8_t kCcrGreater   = 0x00u;
constexpr uint8_t kCcrLess      = 0x19u;
constexpr uint8_t kCcrEqual     = 0x04u;
constexpr uint8_t kCcrUnordered = 0x02u;

// A signaling NaN that a conversion to extended passes on is quieted and invalid
MFloat80 Quiet(FpuEnv& env, const MFloat80& x)
{
	if (!x.isSignalingNaN())
		return x;
	env.raiseFlags(FloatFlags::INVALID);
	return MFloat80::fromBits(x.signExp(), x.mantissa() | (1ULL << 62));
}

bool DecodeSrc(const M68kSaneIO& io, FpuEnv& env, uint32_t addr, uint16_t fmt, MFloat80& out)
{
	switch (fmt)
	{
		case kFmtExt:
			out = ReadExt(io, addr);
			return true;
		case kFmtDbl:
			out = Quiet(env, FpuFormats::fromDouble(env, Read64(io, addr)));
			return true;
		case kFmtSgl:
			out = Quiet(env, FpuFormats::fromSingle(env, io.read32(io.ctx, addr)));
			return true;
		case kFmtInt:
			out = MFloat80::fromInt(static_cast<int16_t>(io.read16(io.ctx, addr)));
			return true;
		case kFmtLng:
			out = MFloat80::fromInt(static_cast<int32_t>(io.read32(io.ctx, addr)));
			return true;
		case kFmtCmp:
		{
			const uint64_t raw = Read64(io, addr);
			out = (raw == 0x8000000000000000ULL) ? SaneNaN(kNanComp) : MFloat80::fromInt(static_cast<int64_t>(raw));
			return true;
		}
		default:
			return false;
	}
}

// Stores an extended value in a format: the narrower formats round by the rounding direction of env, and a value that an integer
// format cannot hold is invalid and gives the most negative number (the NaN, for a comp). The exceptions are in env.
bool StoreFormat(const M68kSaneIO& io, FpuEnv& env, uint16_t fmt, const MFloat80& v, uint32_t addr)
{
	switch (fmt)
	{
		case kFmtExt:
			WriteExt(io, addr, v);
			return true;
		case kFmtDbl:
			Write64(io, addr, FpuFormats::toDouble(env, v));
			return true;
		case kFmtSgl:
			io.write32(io.ctx, addr, FpuFormats::toSingle(env, v));
			return true;
		case kFmtInt:
		case kFmtLng:
		case kFmtCmp:
		{
			const uint8_t before = env.flags();
			env.clearFlags();
			int64_t r;
			if (v.isNaN() || v.isInfinite())
			{
				env.raiseFlags(FloatFlags::INVALID | (v.isSignalingNaN() ? FloatFlags::SIG_NAN : 0));
				r = fmt == kFmtInt ? INT16_MIN : fmt == kFmtLng ? INT32_MIN : INT64_MIN;
			}
			else if (fmt == kFmtCmp)
			{
				r = env.toInt64(v);
				if (r == INT64_MIN)
					env.raiseFlags(FloatFlags::INVALID);
			}
			else
			{
				const int bits = fmt == kFmtInt ? 16 : 32;
				r = FpuFormats::toInteger(env, v, bits);
				if (env.flags() & FloatFlags::INVALID)
					r = bits == 16 ? INT16_MIN : INT32_MIN;
			}
			const uint8_t got = env.flags();
			env.clearFlags();
			env.raiseFlags(static_cast<uint8_t>(before | got));
			if (fmt == kFmtInt)
				io.write16(io.ctx, addr, static_cast<uint16_t>(r));
			else if (fmt == kFmtLng)
				io.write32(io.ctx, addr, static_cast<uint32_t>(r));
			else
				Write64(io, addr, static_cast<uint64_t>(r));
			return true;
		}
		default:
			return false;
	}
}

// The class of the number in memory in a format (Table 20-2), negated for a negative number
bool ClassOf(const M68kSaneIO& io, uint16_t fmt, uint32_t addr, int16_t& out)
{
	int cls;
	bool neg;
	switch (fmt)
	{
		case kFmtExt:
		{
			const MFloat80 x = ReadExt(io, addr);
			neg = x.sign();
			if (x.biasedExponent() == 0x7FFFu)
				cls = (x.mantissa() << 1) == 0 ? 3 : (x.mantissa() & (1ULL << 62) ? 2 : 1);
			else if (x.biasedExponent() == 0)
				cls = x.mantissa() == 0 ? 4 : (x.mantissa() >> 63 ? 5 : 6);
			else
				cls = 5;
			break;
		}
		case kFmtDbl:
		{
			const uint64_t raw = Read64(io, addr);
			const uint64_t e = (raw >> 52) & 0x7FFu, f = raw & 0xFFFFFFFFFFFFFULL;
			neg = raw >> 63;
			cls = e == 0x7FFu ? (f == 0 ? 3 : (f >> 51 ? 2 : 1)) : (e == 0 ? (f == 0 ? 4 : 6) : 5);
			break;
		}
		case kFmtSgl:
		{
			const uint32_t raw = io.read32(io.ctx, addr);
			const uint32_t e = (raw >> 23) & 0xFFu, f = raw & 0x7FFFFFu;
			neg = raw >> 31;
			cls = e == 0xFFu ? (f == 0 ? 3 : (f >> 22 ? 2 : 1)) : (e == 0 ? (f == 0 ? 4 : 6) : 5);
			break;
		}
		case kFmtCmp:
		{
			const uint64_t raw = Read64(io, addr);
			neg = raw >> 63;
			cls = raw == 0x8000000000000000ULL ? 2 : (raw == 0 ? 4 : 5);
			break;
		}
		default:
			return false;
	}
	out = static_cast<int16_t>(neg ? -cls : cls);
	return true;
}
} // namespace
} // namespace m68k_sane

bool m68k_sane_pack4(const M68kSaneIO& io, uint32_t& pc, uint32_t& sp, uint8_t& ccr, uint32_t& d0)
{
	using namespace m68k_sane;

	const uint16_t opword = io.read16(io.ctx, sp + 4);
	if (opword & 0xC700u)
		return false;

	const uint8_t op = static_cast<uint8_t>(opword & 0xFFu);
	const uint16_t fmt = opword & kFmtMask;
	const uint16_t env_word = io.read16(io.ctx, kEnvAddr);

	Call c { io, pc, sp, ccr, d0, kPackFp, io.read32(io.ctx, sp), opword, env_word, Pack4Args(op) };
	const uint32_t dst_addr = io.read32(io.ctx, sp + 6);

	// Environment and halt control touch no arithmetic; they are served whatever the rounding precision says
	switch (op)
	{
		case kOpGetEnv:
			io.write16(io.ctx, dst_addr, env_word);
			return Complete(c, env_word, 0, ccr, d0);
		case kOpSetEnv:
			// the exceptions that the new environment holds do not halt
			return Complete(c, static_cast<uint16_t>(io.read16(io.ctx, dst_addr) & ~kEnvUnused), 0, ccr, d0);
		case kOpGetHv:
			io.write32(io.ctx, dst_addr, io.read32(io.ctx, kHaltVectorAddr));
			return Complete(c, env_word, 0, ccr, d0);
		case kOpSetHv:
			io.write32(io.ctx, kHaltVectorAddr, io.read32(io.ctx, dst_addr));
			return Complete(c, env_word, 0, ccr, d0);
		case kOpTestXcp:
		{
			const uint16_t index = io.read16(io.ctx, dst_addr);
			io.write8(io.ctx, dst_addr, index < 5 && (env_word & (kExcInvalid << index)) != 0 ? 1 : 0);
			return Complete(c, env_word, 0, ccr, d0);
		}
		case kOpSetXcp:
		{
			// stimulates the exception: its flag is set and, if its halt is enabled, the halt is taken
			const uint16_t index = io.read16(io.ctx, dst_addr);
			const uint16_t flag = index < 5 ? static_cast<uint16_t>(kExcInvalid << index) : 0;
			return Complete(c, env_word | flag, flag, ccr, d0);
		}
		case kOpProcEntry:
			io.write16(io.ctx, dst_addr, env_word);
			return Complete(c, 0, 0, ccr, d0);
		case kOpProcExit:
		{
			// the environment passed, with the exceptions that the procedure raised, which are stimulated again
			const uint16_t saved = env_word & kEnvFlagMask;
			const uint16_t env_in = static_cast<uint16_t>(io.read16(io.ctx, dst_addr) & ~kEnvUnused);
			return Complete(c, env_in | saved, saved, ccr, d0);
		}
		default:
			break;
	}

	// The rounding precision applies to the arithmetic and to the conversions to extended (both directions of FX2X), and to
	// double when the precision is single; the other conversions and operations are not affected (Apple Numerics Manual,
	// Ch. 7, "Rounding precision")
	const bool arithmetic = op == kOpAdd || op == kOpSub || op == kOpMul || op == kOpDiv || op == kOpSqrt;
	const bool honors_precision = arithmetic || op == kOpZ2X || op == kOpDec2X || (op == kOpX2Z && (fmt == kFmtDbl || fmt == kFmtExt));
	FpuEnv env;
	if (!ConfigureEnv(honors_precision ? env_word : static_cast<uint16_t>(env_word & ~kEnvPrecMask), env))
		return false;

	bool write_dst = false;
	bool write_src = false;
	bool update_ccr = false;
	bool update_d0 = false;
	bool write_sgl = false;
	bool write_dbl = false;
	bool done = false;

	uint32_t src_addr = 0;
	MFloat80 res;
	uint8_t next_ccr = ccr;
	int16_t quo7 = 0;
	uint32_t next_sgl = 0;
	uint64_t next_dbl = 0;

	switch (op)
	{
		case kOpAdd:
		case kOpSub:
		case kOpMul:
		case kOpDiv:
		case kOpCmp:
		case kOpCpx:
		case kOpRem:
		{
			src_addr = io.read32(io.ctx, sp + 10);
			const MFloat80 dst = ReadExt(io, dst_addr);
			MFloat80 src;
			if (!DecodeSrc(io, env, src_addr, fmt, src))
				return false;
			if (op == kOpCmp || op == kOpCpx)
			{
				update_ccr = true;
				if (dst.isNaN() || src.isNaN())
				{
					if (op == kOpCpx || dst.isSignalingNaN() || src.isSignalingNaN())
						env.raiseFlags(FloatFlags::INVALID);
					next_ccr = kCcrUnordered;
				}
				else if (env.eq(dst, src))
				{
					next_ccr = kCcrEqual;
				}
				else if (env.lt(dst, src))
				{
					next_ccr = kCcrLess;
				}
				else
				{
					next_ccr = kCcrGreater;
				}
				break;
			}
			write_dst = true;
			if (op == kOpRem)
			{
				env.setPrecision(Precision::EXTENDED);
				res = SaneRem(env, dst, src, quo7);
				update_d0 = true;
				break;
			}
			uint8_t nan_code = kNanAdd;
			if (op == kOpAdd)
				res = env.add(dst, src);
			else if (op == kOpSub)
				res = env.sub(dst, src);
			else if (op == kOpMul)
			{
				nan_code = kNanMul;
				res = env.mul(dst, src);
			}
			else
			{
				nan_code = kNanDiv;
				res = env.div(dst, src);
			}
			if (!dst.isNaN() && !src.isNaN() && res.isNaN())
				res = SaneNaN(nan_code);
			break;
		}
		case kOpNeg:
		case kOpAbs:
		{
			if (fmt != kFmtExt)
				return false;
			write_dst = true;
			const MFloat80 dst = ReadExt(io, dst_addr);
			res = (op == kOpNeg) ? -dst : dst.abs();
			break;
		}
		case kOpCopySgn:
		{
			// SRC receives its own value with the sign of DST; the formats are extended, double or single
			src_addr = io.read32(io.ctx, sp + 10);
			if (fmt == kFmtExt)
			{
				write_src = true;
				const MFloat80 dst = ReadExt(io, dst_addr);
				const MFloat80 src = ReadExt(io, src_addr);
				const uint16_t se = static_cast<uint16_t>((src.signExp() & 0x7FFFu) | (dst.signExp() & 0x8000u));
				res = MFloat80::fromBits(se, src.mantissa());
			}
			else if (fmt == kFmtDbl)
			{
				write_dbl = true;
				next_dbl = (Read64(io, src_addr) & 0x7FFFFFFFFFFFFFFFULL) | (Read64(io, dst_addr) & 0x8000000000000000ULL);
			}
			else if (fmt == kFmtSgl)
			{
				write_sgl = true;
				next_sgl = (io.read32(io.ctx, src_addr) & 0x7FFFFFFFu) | (io.read32(io.ctx, dst_addr) & 0x80000000u);
			}
			else
			{
				return false;
			}
			break;
		}
		case kOpSqrt:
		case kOpRint:
		case kOpTint:
		case kOpLogb:
		{
			if (fmt != kFmtExt)
				return false;
			write_dst = true;
			const MFloat80 dst = ReadExt(io, dst_addr);
			if (op == kOpSqrt)
			{
				res = env.sqrt(dst);
				if (!dst.isNaN() && res.isNaN())
					res = SaneNaN(kNanSqrt);
			}
			else if (op == kOpRint || op == kOpTint)
			{
				env.setPrecision(Precision::EXTENDED);
				if (op == kOpTint)
					env.setRoundingMode(RoundingMode::ZERO);
				res = env.roundToInt(dst);
			}
			else
			{
				res = SaneLogb(env, dst);
			}
			break;
		}
		case kOpScalb:
		{
			if (fmt != kFmtExt)
				return false;
			src_addr = io.read32(io.ctx, sp + 10);
			write_dst = true;
			const MFloat80 dst = ReadExt(io, dst_addr);
			const int16_t scale_n = static_cast<int16_t>(io.read16(io.ctx, src_addr));
			env.setPrecision(Precision::EXTENDED);
			res = env.scale(dst, MFloat80::fromInt(scale_n));
			break;
		}
		case kOpNext:
		{
			src_addr = io.read32(io.ctx, sp + 10);
			if (fmt == kFmtSgl)
			{
				next_sgl = NextIeee<uint32_t, 32, 0x7F800000u, 0x00800000u>(
					env, io.read32(io.ctx, src_addr), io.read32(io.ctx, dst_addr));
				write_sgl = true;
			}
			else if (fmt == kFmtDbl)
			{
				next_dbl = NextIeee<uint64_t, 64, 0x7FF0000000000000ULL, 0x0010000000000000ULL>(
					env, Read64(io, src_addr), Read64(io, dst_addr));
				write_dbl = true;
			}
			else if (fmt == kFmtExt)
			{
				res = NextExtended(env, ReadExt(io, src_addr), ReadExt(io, dst_addr));
				write_src = true;
			}
			else
			{
				return false;
			}
			break;
		}
		case kOpZ2X:
		{
			// DST (extended) := SRC, of any format; an extended source is copied as it is
			src_addr = io.read32(io.ctx, sp + 10);
			write_dst = true;
			if (fmt == kFmtExt)
				res = ReadExt(io, src_addr);
			else if (!DecodeSrc(io, env, src_addr, fmt, res))
				return false;
			if (env.precision() != Precision::EXTENDED)
				res = env.round(res);
			break;
		}
		case kOpX2Z:
		{
			// DST (any format) := SRC (extended); the stored value is rounded by the rounding direction, and an extended or
			// double value by the precision too (for a double, only a single precision rounds more than the format does)
			src_addr = io.read32(io.ctx, sp + 10);
			MFloat80 src = ReadExt(io, src_addr);
			if ((fmt == kFmtExt && env.precision() != Precision::EXTENDED) || (fmt == kFmtDbl && env.precision() == Precision::SINGLE))
				src = env.round(src);
			if (!StoreFormat(io, env, fmt, src, dst_addr))
				return false;
			done = true;
			break;
		}
		case kOpClass:
		{
			src_addr = io.read32(io.ctx, sp + 10);
			int16_t cls;
			if (!ClassOf(io, fmt, src_addr, cls))
				return false;
			io.write16(io.ctx, dst_addr, static_cast<uint16_t>(cls));
			done = true;
			break;
		}
		case kOpX2Dec:
		{
			// DST (decimal record) := SRC according to SRC2 (decform); the pushes are SRC2, SRC, DST
			src_addr = io.read32(io.ctx, sp + 10);
			const uint32_t form_addr = io.read32(io.ctx, sp + 14);
			MFloat80 src;
			if (!DecodeSrc(io, env, src_addr, fmt, src))
				return false;
			if (BinaryToDecimal(io, src, dst_addr, form_addr, env.roundingMode()))
				env.raiseFlags(FloatFlags::INEXACT);
			done = true;
			break;
		}
		case kOpDec2X:
		{
			// DST (any format) := SRC (decimal record); the value is rounded once, to the precision of a narrower destination
			// and, for an extended or double one, to the rounding precision if that is narrower still
			src_addr = io.read32(io.ctx, sp + 10);
			if (fmt != kFmtExt && fmt != kFmtDbl && fmt != kFmtSgl && fmt != kFmtInt && fmt != kFmtLng && fmt != kFmtCmp)
				return false;
			Precision prec = fmt == kFmtDbl ? Precision::DOUBLE : fmt == kFmtSgl ? Precision::SINGLE : Precision::EXTENDED;
			if ((fmt == kFmtExt || fmt == kFmtDbl) && static_cast<int>(env.precision()) < static_cast<int>(prec))
				prec = env.precision();
			env.setPrecision(prec);
			const MFloat80 v = DecimalToBinary(io, env, src_addr);
			env.setPrecision(Precision::EXTENDED);
			if (!StoreFormat(io, env, fmt, v, dst_addr))
				return false;
			done = true;
			break;
		}
		default:
			return false;
	}
	(void) done;

	const uint16_t raised = MapRaisedFlags(env.flags());

	if (write_dst)
		WriteExt(io, dst_addr, res);
	else if (write_src)
		WriteExt(io, src_addr, res);
	else if (write_sgl)
		io.write32(io.ctx, src_addr, next_sgl);
	else if (write_dbl)
		Write64(io, src_addr, next_dbl);

	return Complete(c, static_cast<uint16_t>(env_word | raised), raised, update_ccr ? next_ccr : ccr,
		update_d0 ? ((d0 & 0xFFFF0000u) | static_cast<uint16_t>(quo7)) : d0);
}

// The return of the halt handler into the package (the engine's halt-return stub): the registers are restored from
// the MISC record, and the caller's frame is popped as the interrupted call would have.
bool m68k_sane_halt_return(const M68kSaneIO& io, uint32_t& pc, uint32_t& sp, uint8_t& ccr, uint32_t& d0)
{
	const uint32_t misc = sp;
	const uint16_t pack = io.read16(io.ctx, misc + 8);
	const uint16_t nargs = io.read16(io.ctx, misc + 10);
	if ((pack != m68k_sane::kPackFp && pack != m68k_sane::kPackElems && pack != m68k_sane::kPackDecStr) || nargs > 3)
		return false;
	const uint32_t frame = misc + 12;
	ccr = static_cast<uint8_t>(io.read16(io.ctx, misc + 2));
	d0 = io.read32(io.ctx, misc + 4);
	pc = io.read32(io.ctx, frame);
	sp = frame + 6u + 4u * nargs;
	return true;
}
