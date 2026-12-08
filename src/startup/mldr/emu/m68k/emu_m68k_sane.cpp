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

// Engine-native SANE Pack4 (_FP68K, 0xA9EB) arithmetic and comparisons (plan task T6a).
// Uses Moira's portable software FpuEnv/MFloat80/FpuFormats (MIT) so x86_64 and aarch64 hosts
// produce bit-identical IEEE 754 / SANE 80-bit extended results without host long double.
//
// Specification (rung 3, Apple Numerics Manual 2nd ed., 1988; rung 2, Multiversal SANE.yaml):
// - Table 2-7: 80-bit extended format (e=0..32766 with explicit integer bit I=1/0, e=32767 Inf/NaN)
// - Table 5-1: SANE quiet NaN codes (bits 55..48, bit 62 set)
// - Table 20-1: FCMP/FCPX CCR results (X, N, Z, V, C) and FREM D0.W 7-bit signed quotient
// - Table 22-1: MC68000 SANE environment word at 0x0A4A (rounding, sticky flags, halts)

#include "emu_m68k_sane.h"

#include <bit>
#include <cstdint>

#include "FPU/FpuEnv.h"
#include "FPU/FpuFormats.h"

namespace
{
using moira::FloatFlags;
using moira::FpuEnv;
using moira::FpuFormats;
using moira::MFloat80;
using moira::Precision;
using moira::RoundingMode;

// Low-memory address of the 6-byte SANE state (2-byte env word + 4-byte halt vector; GUESS C56).
constexpr uint32_t kSaneEnvAddr = 0x0A4Au;

// Environment word fields (Apple Numerics Manual, Table 22-1).
constexpr uint16_t kEnvRndMask  = 0x6000u;
constexpr uint16_t kEnvPrecMask = 0x0060u;
constexpr uint16_t kEnvHaltMask = 0x001Fu;
constexpr uint16_t kEnvExcInv   = 0x1000u;
constexpr uint16_t kEnvExcUnfl  = 0x0800u;
constexpr uint16_t kEnvExcOvfl  = 0x0400u;
constexpr uint16_t kEnvExcDiv0  = 0x0200u;
constexpr uint16_t kEnvExcInex  = 0x0100u;

// Opword operand format codes (Multiversal SANE.yaml, Apple Numerics Manual).
constexpr uint16_t kFmtMask     = 0x3800u;
constexpr uint16_t kOpwordBad   = 0xC700u;
constexpr uint16_t kFmtExt      = 0x0000u;
constexpr uint16_t kFmtDbl      = 0x0800u;
constexpr uint16_t kFmtSgl      = 0x1000u;
constexpr uint16_t kFmtInt      = 0x2000u;
constexpr uint16_t kFmtLng      = 0x2800u;
constexpr uint16_t kFmtCmp      = 0x3000u;

// Pack4 operation codes in T6a scope.
constexpr uint8_t kOpAdd     = 0x00u;
constexpr uint8_t kOpSub     = 0x02u;
constexpr uint8_t kOpMul     = 0x04u;
constexpr uint8_t kOpDiv     = 0x06u;
constexpr uint8_t kOpCmp     = 0x08u;
constexpr uint8_t kOpCpx     = 0x0Au;
constexpr uint8_t kOpRem     = 0x0Cu;
constexpr uint8_t kOpNeg     = 0x0Du;
constexpr uint8_t kOpAbs     = 0x0Fu;
constexpr uint8_t kOpCopySgn = 0x11u;
constexpr uint8_t kOpSqrt    = 0x12u;
constexpr uint8_t kOpNext    = 0x13u;
constexpr uint8_t kOpRint    = 0x14u;
constexpr uint8_t kOpTint    = 0x16u;
constexpr uint8_t kOpScalb   = 0x18u;
constexpr uint8_t kOpLogb    = 0x1Au;

// SANE NaN codes (Apple Numerics Manual, Table 5-1).
constexpr uint8_t kNanSqrt = 1u;
constexpr uint8_t kNanAdd  = 2u;
constexpr uint8_t kNanDiv  = 4u;
constexpr uint8_t kNanMul  = 8u;
constexpr uint8_t kNanRem  = 9u;
constexpr uint8_t kNanComp = 20u;

// 68000 CCR bits (X=4, N=3, Z=2, V=1, C=0) for SANE comparisons (Table 20-1).
constexpr uint8_t kCcrGreater   = 0x00u;
constexpr uint8_t kCcrLess      = 0x19u;
constexpr uint8_t kCcrEqual     = 0x04u;
constexpr uint8_t kCcrUnordered = 0x02u;

uint64_t Read64(const M68kSaneIO& io, uint32_t addr)
{
	return (static_cast<uint64_t>(io.read32(io.ctx, addr)) << 32) | io.read32(io.ctx, addr + 4);
}

void Write64(const M68kSaneIO& io, uint32_t addr, uint64_t val)
{
	io.write32(io.ctx, addr, static_cast<uint32_t>(val >> 32));
	io.write32(io.ctx, addr + 4, static_cast<uint32_t>(val));
}

MFloat80 ReadExt(const M68kSaneIO& io, uint32_t addr)
{
	const uint16_t se = io.read16(io.ctx, addr);
	return MFloat80::fromBits(se, Read64(io, addr + 2));
}

void WriteExt(const M68kSaneIO& io, uint32_t addr, const MFloat80& val)
{
	io.write16(io.ctx, addr, val.signExp());
	Write64(io, addr + 2, val.mantissa());
}

constexpr MFloat80 SaneNaN(uint8_t code)
{
	return MFloat80::fromBits(0x7FFFu, 0x4000000000000000ULL | (static_cast<uint64_t>(code) << 48));
}

constexpr bool IsZero(const MFloat80& x)
{
	return x.biasedExponent() < 0x7FFFu && x.mantissa() == 0;
}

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
		out |= kEnvExcInv;
	// FP68K signals underflow only when the result is both tiny and inexact (Apple Numerics Manual Ch. 22).
	if ((flags & FloatFlags::UNFL) && (flags & FloatFlags::INEXACT))
		out |= kEnvExcUnfl;
	if (flags & FloatFlags::OVFL)
		out |= kEnvExcOvfl;
	if (flags & FloatFlags::DIV_BY_ZERO)
		out |= kEnvExcDiv0;
	if (flags & FloatFlags::INEXACT)
		out |= kEnvExcInex;
	return out;
}

bool DecodeSrc(const M68kSaneIO& io, FpuEnv& env, uint32_t addr, uint16_t fmt, MFloat80& out)
{
	switch (fmt)
	{
		case kFmtExt:
			out = ReadExt(io, addr);
			return true;
		case kFmtDbl:
			out = FpuFormats::fromDouble(env, Read64(io, addr));
			return true;
		case kFmtSgl:
			out = FpuFormats::fromSingle(env, io.read32(io.ctx, addr));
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
} // namespace

bool m68k_sane_pack4(const M68kSaneIO& io, uint32_t& pc, uint32_t& sp, uint8_t& ccr, uint32_t& d0)
{
	const uint32_t ret = io.read32(io.ctx, sp);
	const uint16_t opword = io.read16(io.ctx, sp + 4);
	if (opword & kOpwordBad)
		return false;

	const uint8_t op = static_cast<uint8_t>(opword & 0xFFu);
	const uint16_t fmt = opword & kFmtMask;
	const uint32_t dst_addr = io.read32(io.ctx, sp + 6);

	const uint16_t env_word = io.read16(io.ctx, kSaneEnvAddr);
	FpuEnv env;
	if (!ConfigureEnv(env_word, env))
		return false;

	bool is_unary = false;
	bool write_dst = false;
	bool write_src = false;
	bool update_ccr = false;
	bool update_d0 = false;
	bool write_sgl = false;
	bool write_dbl = false;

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
			is_unary = true;
			write_dst = true;
			const MFloat80 dst = ReadExt(io, dst_addr);
			res = (op == kOpNeg) ? -dst : dst.abs();
			break;
		}
		case kOpCopySgn:
		{
			if (fmt != kFmtExt)
				return false;
			src_addr = io.read32(io.ctx, sp + 10);
			write_src = true;
			const MFloat80 dst = ReadExt(io, dst_addr);
			const MFloat80 src = ReadExt(io, src_addr);
			const uint16_t se = static_cast<uint16_t>((src.signExp() & 0x7FFFu) | (dst.signExp() & 0x8000u));
			res = MFloat80::fromBits(se, src.mantissa());
			break;
		}
		case kOpSqrt:
		case kOpRint:
		case kOpTint:
		case kOpLogb:
		{
			if (fmt != kFmtExt)
				return false;
			is_unary = true;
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
		default:
			return false;
	}

	const uint16_t raised = MapRaisedFlags(env.flags());
	if (((raised >> 8) & (env_word & kEnvHaltMask)) != 0)
		return false;

	if (write_dst)
		WriteExt(io, dst_addr, res);
	else if (write_src)
		WriteExt(io, src_addr, res);
	else if (write_sgl)
		io.write32(io.ctx, src_addr, next_sgl);
	else if (write_dbl)
		Write64(io, src_addr, next_dbl);

	if (raised != 0)
		io.write16(io.ctx, kSaneEnvAddr, static_cast<uint16_t>(env_word | raised));
	if (update_ccr)
		ccr = next_ccr;
	if (update_d0)
		d0 = (d0 & 0xFFFF0000u) | static_cast<uint16_t>(quo7);

	sp += is_unary ? 10u : 14u;
	pc = ret;
	return true;
}
