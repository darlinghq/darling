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

// What the engine-native SANE packages (FP68K, Elems68K, DecStr68K) share: the guest memory accessors, the
// environment word, NaN codes and the end of a call, which returns to the caller or enters the halt vector.
//
// Specification: Apple Numerics Manual (2nd ed., 1988), chapters 19 to 25 and appendix E.

#ifndef _MLDR_EMU_M68K_SANE_IMPL_H_
#define _MLDR_EMU_M68K_SANE_IMPL_H_

#include <cstddef>
#include <cstdint>
#include <new>

#include "emu_m68k_sane.h"
#include "FPU/FpuEnv.h"
#include "FPU/FpuFormats.h"

namespace m68k_sane
{
// The allocator of the digit strings: the library's own operator new, called from code compiled in place. A std::string would call the
// C++ library's out-of-line string code, which allocates with the C++ library's operator new and not with the engine's.
template <class T>
struct Alloc
{
	typedef T value_type;
	Alloc() = default;
	template <class U> Alloc(const Alloc<U>&) {}
	T* allocate(std::size_t n) { return static_cast<T*>(::operator new(n * sizeof(T))); }
	void deallocate(T* p, std::size_t) { ::operator delete(p); }
	template <class U> bool operator==(const Alloc<U>&) const { return true; }
	template <class U> bool operator!=(const Alloc<U>&) const { return false; }
};
}

#define SANE_DECIMAL_ALLOCATOR m68k_sane::Alloc<char>
#include "SaneDecimal.h"

namespace m68k_sane
{
using moira::FloatFlags;
using moira::FpuEnv;
using moira::FpuFormats;
using moira::MFloat80;
using moira::Precision;
using moira::RoundingMode;

// Low-memory address of the 6-byte SANE state: the 2-byte environment word, then the 4-byte halt vector (GUESS C56).
constexpr uint32_t kEnvAddr = 0x0A4Au;
constexpr uint32_t kHaltVectorAddr = 0x0A4Cu;

// Environment word fields (Table 22-1): the exception flags are bits 8 to 12 and the enabled halts bits 0 to 4, in the order
// invalid, underflow, overflow, divide-by-zero, inexact.
constexpr uint16_t kEnvRndMask  = 0x6000u;
constexpr uint16_t kEnvPrecMask = 0x0060u;
constexpr uint16_t kEnvHaltMask = 0x001Fu;
constexpr uint16_t kEnvFlagMask = 0x1F00u;
constexpr uint16_t kEnvUnused   = 0x8080u;
constexpr uint16_t kExcInvalid  = 0x0100u;
constexpr uint16_t kExcUnfl     = 0x0200u;
constexpr uint16_t kExcOvfl     = 0x0400u;
constexpr uint16_t kExcDiv0     = 0x0800u;
constexpr uint16_t kExcInexact  = 0x1000u;

// Operand format codes in the opword (Appendix E).
constexpr uint16_t kFmtMask = 0x3800u;
constexpr uint16_t kFmtExt  = 0x0000u;
constexpr uint16_t kFmtDbl  = 0x0800u;
constexpr uint16_t kFmtSgl  = 0x1000u;
constexpr uint16_t kFmtInt  = 0x2000u;
constexpr uint16_t kFmtLng  = 0x2800u;
constexpr uint16_t kFmtCmp  = 0x3000u;

// SANE NaN codes (Table 5-1).
constexpr uint8_t kNanSqrt   = 1u;
constexpr uint8_t kNanAdd    = 2u;
constexpr uint8_t kNanDiv    = 4u;
constexpr uint8_t kNanMul    = 8u;
constexpr uint8_t kNanRem    = 9u;
constexpr uint8_t kNanAscBin = 17u;
constexpr uint8_t kNanComp   = 20u;
constexpr uint8_t kNanZero   = 21u;
constexpr uint8_t kNanTrig   = 33u;
constexpr uint8_t kNanInvTrig = 34u;
constexpr uint8_t kNanLog    = 36u;
constexpr uint8_t kNanPower  = 37u;
constexpr uint8_t kNanFinan  = 38u;

// The packages, for the frame of a halt.
constexpr uint16_t kPackFp = 4u;
constexpr uint16_t kPackElems = 5u;
constexpr uint16_t kPackDecStr = 7u;

inline uint64_t Read64(const M68kSaneIO& io, uint32_t addr)
{
	return (static_cast<uint64_t>(io.read32(io.ctx, addr)) << 32) | io.read32(io.ctx, addr + 4);
}

inline void Write64(const M68kSaneIO& io, uint32_t addr, uint64_t val)
{
	io.write32(io.ctx, addr, static_cast<uint32_t>(val >> 32));
	io.write32(io.ctx, addr + 4, static_cast<uint32_t>(val));
}

inline MFloat80 ReadExt(const M68kSaneIO& io, uint32_t addr)
{
	const uint16_t se = io.read16(io.ctx, addr);
	return MFloat80::fromBits(se, Read64(io, addr + 2));
}

inline void WriteExt(const M68kSaneIO& io, uint32_t addr, const MFloat80& val)
{
	io.write16(io.ctx, addr, val.signExp());
	Write64(io, addr + 2, val.mantissa());
}

// A quiet NaN with a SANE NaN code: the code is bits 55 to 48 of the significand (Table 5-1)
constexpr MFloat80 SaneNaN(uint8_t code)
{
	return MFloat80::fromBits(0x7FFFu, 0x4000000000000000ULL | (static_cast<uint64_t>(code) << 48));
}

constexpr bool IsZero(const MFloat80& x)
{
	return x.biasedExponent() < 0x7FFFu && x.mantissa() == 0;
}

// The rounding direction, precision and exponent range of the arithmetic from the environment word. False for the
// reserved precision.
bool ConfigureEnv(uint16_t env_word, FpuEnv& env);

// The exception flags of the environment word for the flags that a computation raised.
uint16_t MapRaisedFlags(uint8_t flags);

// The registers and arguments of one call of a package: the stack holds the return address, the opword and then the operand
// addresses, the first argument pushed deepest (destination on top).
struct Call
{
	const M68kSaneIO& io;
	uint32_t& pc;
	uint32_t& sp;
	uint8_t& ccr;
	uint32_t& d0;
	uint16_t pack;
	uint32_t ret;
	uint16_t opword;
	uint16_t env_word;
	int nargs = 0;

	// The address that is argument i: 0 is the one on top of the stack (the destination)
	uint32_t Arg(int i) const { return io.read32(io.ctx, sp + 6 + 4 * static_cast<uint32_t>(i)); }
};

// Ends a call: stores the environment word (env_word_after already holds the flags that were raised), delivers the
// registers, and either returns to the caller, popping the arguments, or, if a raised exception has its halt enabled
// and a halt vector is set, calls the halt vector with the frame of Figure 23-1. `raised` is the flags of this operation in
// the environment word's positions. Returns false if the call cannot end (nothing was changed).
bool Complete(Call& c, uint16_t env_word_after, uint16_t raised, uint8_t ccr_out, uint32_t d0_out);

// The decimal conversions of FP68K and the scanner and formatter of DecStr68K (emu_m68k_sane_dec.cpp)

// FX2DEC etc: the value x to the decimal record at dec_addr, as the decform at form_addr asks
// (the digits are rounded in the direction `mode`; the result is true if that changed the value, which is inexact)
bool BinaryToDecimal(const M68kSaneIO& io, const MFloat80& x, uint32_t dec_addr, uint32_t form_addr, RoundingMode mode);

// FDEC2X etc: the decimal record at dec_addr, rounded by env (its precision and rounding direction) to an extended number;
// the NaNs and the invalid of a comp are the caller's
MFloat80 DecimalToBinary(const M68kSaneIO& io, FpuEnv& env, uint32_t dec_addr);

// DecStr68K
bool DecStrCall(Call& c);

} // namespace m68k_sane

#endif // _MLDR_EMU_M68K_SANE_IMPL_H_
