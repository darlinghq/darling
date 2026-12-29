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

// ADD, SUB, CMP, ADDA, SUBA, CMPA, ADDI, SUBI, CMPI, ADDQ, SUBQ, NEG and CMPM. TST is the move family's.

#include "emu_m68k_jit_emit.h"

namespace m68k_jit
{
namespace
{
// what `value` of the Insn says: the result is written to `to`, and `to` is subtracted from `from`, not `from` from `to`
enum : int32_t { kKeep = 1, kReverse = 2 };

// An operand as SLJIT takes it
struct Value
{
	sljit_s32 src;
	sljit_sw srcw;
};

// The value of an operand; `loaded` is where one from memory is
Value Operand(const Ea& ea, sljit_s32 loaded)
{
	switch (ea.mode)
	{
		case Mode::Dn: return { REG(D(ea.reg)) };
		case Mode::An: return { REG(A(ea.reg)) };
		case Mode::Imm: return { SLJIT_IMM, ea.disp };
		default: return { loaded, 0 };
	}
}

Value Load(Emitter& e, sljit_s32 reg, Value v, unsigned shift)
{
	if (v.src == SLJIT_IMM)
		return { SLJIT_IMM, static_cast<sljit_s32>(static_cast<uint32_t>(v.srcw) << shift) };
	if (!shift)
		return v;
	sljit_emit_op2(e.c, SLJIT_SHL32, reg, 0, v.src, v.srcw, SLJIT_IMM, shift);
	return { reg, 0 };
}

// R2 = a op b, and the flags of it
void Operate(Emitter& e, const Insn& i, Value a, Value b)
{
	sljit_compiler* const c = e.c;
	const bool carry = i.writes & (kC | kX);
	const sljit_s32 other = carry ? SLJIT_SET_CARRY : i.writes & kV ? SLJIT_SET_OVERFLOW : 0;
	sljit_emit_op2(c, i.op | SLJIT_SET_Z | other, SLJIT_R2, 0, a.src, a.srcw, b.src, b.srcw);
	if (carry)
		e.StoreCondition(SLJIT_CARRY, i.writes, kC, SR(c), kX, SR(x));
	if (i.writes & kV)
	{
		// the hosts' operations set all of their conditions
		if (carry)
			sljit_set_current_flags(c, SLJIT_CURRENT_FLAGS_32 | SLJIT_SET_Z | SLJIT_SET_OVERFLOW
				| (i.op == SLJIT_ADD32 ? SLJIT_CURRENT_FLAGS_ADD : SLJIT_CURRENT_FLAGS_SUB));
		e.StoreCondition(SLJIT_OVERFLOW, i.writes, kV, SR(v));
	}
	if (i.writes & kZ)
		e.StoreCondition(SLJIT_EQUAL, i.writes, kZ, SR(z));
	e.StoreSign(i.writes);
}

// Only `to` is stored to, and then `from` is not in memory. That store can fault after the load (a read-only page), and
// the second load of CMPM can too: nothing is committed before them.
void EmitArith(Emitter& e, const Insn& i, uint32_t index)
{
	sljit_compiler* const c = e.c;
	// an address register takes all 32 bits of the result, and a word source with its sign
	const bool address = i.to.mode == Mode::An;
	const unsigned size = address ? 4 : i.size;
	// with no flags to compute, the low bytes of a 32-bit operation are the narrower one's
	const unsigned shift = i.writes ? 32 - 8 * size : 0;
	const bool both = InMemory(i.from) && InMemory(i.to);
	if (i.loads)
		e.Mark(i, index);
	Pending source { -1, 0 };
	if (InMemory(i.from))
	{
		e.Address(i.from, i.size, source);
		e.Access(i.size, false);
		source = Emitter::Advance(i.from, i.size);
		if (both)
			e.Move(SLJIT_MOV32, SLJIT_S4, 0, SLJIT_S3, 0);
	}
	if (InMemory(i.to))
	{
		e.Address(i.to, i.size, source);
		if (i.stores)
			e.OnePage(i, index, i.size);
		e.Access(i.size, false);
	}

	Value from = Operand(i.from, both ? SLJIT_S4 : SLJIT_S3);
	Value to = Operand(i.to, i.stores ? SLJIT_S4 : SLJIT_S3);
	if (address && i.size == 2 && i.from.mode != Mode::Imm)
	{
		e.Move(SLJIT_MOV32_S16, SLJIT_R1, 0, from.src, from.srcw);
		from = { SLJIT_R1, 0 };
	}
	// (An)+ and -(An) as the source have moved An already when it is the destination
	if (address && i.to.reg == source.reg)
	{
		e.AddressRegister(SLJIT_R0, i.to.reg, source);
		to = { SLJIT_R0, 0 };
	}
	Value left = i.value & kReverse ? from : to;
	Value right = i.value & kReverse ? to : from;

	if (i.stores)
	{
		// S4 keeps what was there for the flags, which are written after the store
		e.Move(SLJIT_MOV32, SLJIT_S4, 0, SLJIT_S3, 0);
		sljit_emit_op2(c, i.op, SLJIT_S3, 0, left.src, left.srcw, right.src, right.srcw);
		e.Access(i.size, true, true);
		e.Commit(Emitter::Advance(i.to, i.size));
		if (i.writes)
		{
			left = Load(e, SLJIT_R0, left, shift);
			right = Load(e, SLJIT_R1, right, shift);
			Operate(e, i, left, right);
		}
		e.CheckStore(i, index, i.size);
		return;
	}
	left = Load(e, SLJIT_R0, left, shift);
	right = Load(e, SLJIT_R1, right, shift);
	if (i.writes)
		Operate(e, i, left, right);
	else if (i.value & kKeep)
		sljit_emit_op2(c, i.op, SLJIT_R2, 0, left.src, left.srcw, right.src, right.srcw);
	e.Commit(source);
	e.Commit(Emitter::Advance(i.to, i.size));
	if (!(i.value & kKeep))
		return;
	if (shift)
		sljit_emit_op2(c, SLJIT_LSHR32, SLJIT_R2, 0, SLJIT_R2, 0, SLJIT_IMM, shift);
	e.Move(MovOf(size), REG(address ? A(i.to.reg) : D(i.to.reg)), SLJIT_R2, 0);
}

// The operands of the lines 9 (SUB), B (CMP) and D (ADD)
bool DecodeTwo(Source& s, uint32_t pc, uint32_t& off, uint16_t w, Insn& i)
{
	const unsigned mode = (w >> 3) & 7;
	const unsigned opmode = (w >> 6) & 7;
	const int8_t high = (w >> 9) & 7;
	const bool cmp = (w & 0xF000) == 0xB000;
	i.op = (w & 0xF000) == 0xD000 ? SLJIT_ADD32 : SLJIT_SUB32;
	if ((opmode & 3) == 3)
	{
		// ADDA, SUBA, CMPA
		i.size = opmode == 3 ? 2 : 4;
		i.writes = cmp ? kNZVC : 0;
		i.to = { Mode::An, high, -1, false, 0, 0 };
		if (!DecodeEa(s, pc, off, mode, w & 7, i.size, kAll12, i.from))
			return false;
		if (i.from.mode == Mode::Imm && i.size == 2)
			i.from.disp = static_cast<int16_t>(i.from.disp);
		return true;
	}
	i.size = static_cast<uint8_t>(1u << (opmode & 3));
	i.writes = cmp ? kNZVC : kAll;
	if (opmode < 3)
	{
		i.to = { Mode::Dn, high, -1, false, 0, 0 };
		return DecodeEa(s, pc, off, mode, w & 7, i.size, i.size == 1 ? kAll12 & ~Bit(1, 0) : kAll12, i.from);
	}
	if (cmp)
	{
		// CMPM; the other modes are EOR
		i.from = { Mode::PostInc, static_cast<int8_t>(w & 7), -1, false, 0, 0 };
		i.to = { Mode::PostInc, high, -1, false, 0, 0 };
		return mode == 1;
	}
	// modes 0 and 1 are ADDX and SUBX
	i.from = { Mode::Dn, high, -1, false, 0, 0 };
	return DecodeEa(s, pc, off, mode, w & 7, i.size, kMemoryAlterable, i.to);
}

bool DecodeForm(Source& s, uint32_t pc, uint32_t& off, uint16_t w, Insn& i)
{
	const unsigned line = w >> 12;
	if (line == 0x9 || line == 0xB || line == 0xD)
		return DecodeTwo(s, pc, off, w, i);
	const unsigned mode = (w >> 3) & 7;
	const unsigned bits = (w >> 6) & 3;
	if (bits == 3)
		return false;
	i.size = static_cast<uint8_t>(1u << bits);
	i.writes = kAll;
	i.op = SLJIT_SUB32;
	i.from = { Mode::Imm, 0, -1, false, 0, 0 };
	if (line == 5)
	{
		const int32_t data = (w >> 9) & 7;
		i.from.disp = data ? data : 8;
		if (!(w & 0x0100))
			i.op = SLJIT_ADD32;
		// no byte of an address register, and no flags from one
		if (mode == 1)
			i.writes = 0;
		return DecodeEa(s, pc, off, mode, w & 7, i.size, kDataAlterable | (i.size == 1 ? 0 : Bit(1, 0)), i.to);
	}
	if ((w & 0xFF00) == 0x4400)          // NEG: 0 - <ea>
		return DecodeEa(s, pc, off, mode, w & 7, i.size, kDataAlterable, i.to);
	// SUBI, ADDI, CMPI, whose immediate comes before the operand's words
	const unsigned kind = w >> 8;
	if (kind != 0x04 && kind != 0x06 && kind != 0x0C)
		return false;
	unsigned allowed = kDataAlterable;
	if (kind == 0x06)
		i.op = SLJIT_ADD32;
	if (kind == 0x0C)
	{
		i.writes = kNZVC;
		allowed |= Bit(7, 2) | Bit(7, 3);
	}
	return DecodeEa(s, pc, off, 7, 4, i.size, kAll12, i.from)
		&& DecodeEa(s, pc, off, mode, w & 7, i.size, allowed, i.to);
}
}

// `op` of the Insn is SLJIT_ADD32 or SLJIT_SUB32, `from` the source operand and `to` the other one
bool DecodeArith(Source& s, uint32_t pc, uint32_t& off, uint16_t w, Insn& i)
{
	if (!DecodeForm(s, pc, off, w, i))
		return false;
	const unsigned line = w >> 12;
	// CMP, CMPA, CMPM and CMPI
	i.value = line == 0xB || (w & 0xFF00) == 0x0C00 ? 0 : kKeep;
	if ((w & 0xFF00) == 0x4400)
		i.value |= kReverse;
	i.emit = EmitArith;
	i.loads = InMemory(i.from) || InMemory(i.to);
	i.stores = (i.value & kKeep) && InMemory(i.to);
	return true;
}
}
