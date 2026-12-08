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
// - Table 20-1: FCMP/FCPX CCR results (X, N, Z, V, C)
// - Table 22-1: MC68000 SANE environment word at 0x0A4A (rounding, sticky flags, halts)

#include "emu_m68k_sane.h"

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

constexpr uint16_t kEnvRndMask  = 0x6000u, kEnvPrecMask = 0x0060u, kEnvHaltMask = 0x001Fu;
constexpr uint16_t kEnvExcInv   = 0x1000u, kEnvExcUnfl  = 0x0800u, kEnvExcOvfl  = 0x0400u;
constexpr uint16_t kEnvExcDiv0  = 0x0200u, kEnvExcInex  = 0x0100u;

constexpr uint16_t kFmtMask   = 0x3800u, kOpwordBad = 0xC700u;
constexpr uint16_t kFmtExt    = 0x0000u, kFmtDbl    = 0x0800u, kFmtSgl = 0x1000u;
constexpr uint16_t kFmtInt    = 0x2000u, kFmtLng    = 0x2800u, kFmtCmp = 0x3000u;

constexpr uint8_t kOpAdd = 0x00u, kOpSub = 0x02u, kOpMul = 0x04u, kOpDiv = 0x06u;
constexpr uint8_t kOpCmp = 0x08u, kOpCpx = 0x0Au, kOpNeg = 0x0Du, kOpAbs = 0x0Fu;
constexpr uint8_t kOpCopySgn = 0x11u, kOpSqrt = 0x12u;

constexpr uint8_t kNanSqrt = 1u, kNanAdd = 2u, kNanDiv = 4u, kNanMul = 8u, kNanComp = 20u;
constexpr uint8_t kCcrGreater = 0x00u, kCcrLess = 0x19u, kCcrEqual = 0x04u, kCcrUnordered = 0x02u;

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
		case kFmtExt: out = ReadExt(io, addr); return true;
		case kFmtDbl: out = FpuFormats::fromDouble(env, Read64(io, addr)); return true;
		case kFmtSgl: out = FpuFormats::fromSingle(env, io.read32(io.ctx, addr)); return true;
		case kFmtInt: out = MFloat80::fromInt(static_cast<int16_t>(io.read16(io.ctx, addr))); return true;
		case kFmtLng: out = MFloat80::fromInt(static_cast<int32_t>(io.read32(io.ctx, addr))); return true;
		case kFmtCmp:
		{
			const uint64_t raw = Read64(io, addr);
			out = (raw == 0x8000000000000000ULL) ? SaneNaN(kNanComp) : MFloat80::fromInt(static_cast<int64_t>(raw));
			return true;
		}
		default: return false;
	}
}
} // namespace

bool m68k_sane_pack4(const M68kSaneIO& io, uint32_t& pc, uint32_t& sp, uint8_t& ccr, uint32_t& d0)
{
	(void)d0;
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

	bool is_unary = false, write_dst = false, write_src = false, update_ccr = false;
	uint32_t src_addr = 0;
	MFloat80 res;
	uint8_t next_ccr = ccr;

	switch (op)
	{
		case kOpAdd:
		case kOpSub:
		case kOpMul:
		case kOpDiv:
		case kOpCmp:
		case kOpCpx:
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
					next_ccr = kCcrEqual;
				else
					next_ccr = env.lt(dst, src) ? kCcrLess : kCcrGreater;
				break;
			}
			write_dst = true;
			const uint8_t nan_code = (op == kOpMul) ? kNanMul : (op == kOpDiv) ? kNanDiv : kNanAdd;
			res = (op == kOpAdd) ? env.add(dst, src) : (op == kOpSub) ? env.sub(dst, src)
				: (op == kOpMul) ? env.mul(dst, src) : env.div(dst, src);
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
			res = MFloat80::fromBits(static_cast<uint16_t>((src.signExp() & 0x7FFFu) | (dst.signExp() & 0x8000u)),
				src.mantissa());
			break;
		}
		case kOpSqrt:
		{
			if (fmt != kFmtExt)
				return false;
			is_unary = true;
			write_dst = true;
			const MFloat80 dst = ReadExt(io, dst_addr);
			res = env.sqrt(dst);
			if (!dst.isNaN() && res.isNaN())
				res = SaneNaN(kNanSqrt);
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

	if (raised != 0)
		io.write16(io.ctx, kSaneEnvAddr, static_cast<uint16_t>(env_word | raised));
	if (update_ccr)
		ccr = next_ccr;
	sp += is_unary ? 10u : 14u;
	pc = ret;
	return true;
}
