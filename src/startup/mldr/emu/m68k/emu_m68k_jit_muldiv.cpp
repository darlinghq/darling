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

// MULU, MULS, DIVU and DIVS with word and long operands

#include "emu_m68k_jit_emit.h"

namespace m68k_jit
{
namespace
{
// `op` of the Insn is the extension word of the long forms, and made up in that format for the word ones: Dl or Dq in
// bits 14 to 12 and Dh or Dr in bits 2 to 0
constexpr int32_t kSigned = 0x800;
// a 64-bit product or dividend
constexpr int32_t kWide = 0x400;

// Extends a factor, a divisor or a quotient from the operation's size to the host's word
sljit_s32 Extend(const Insn& i)
{
	if (i.op & kSigned)
		return i.size == 2 ? SLJIT_MOV_S16 : SLJIT_MOV_S32;
	return i.size == 2 ? SLJIT_MOV_U16 : SLJIT_MOV_U32;
}

// The operand into S3; the step of its (An)+ or -(An) is left to be committed
void Fetch(Emitter& e, const Insn& i, uint32_t index)
{
	if (i.from.mode == Mode::Dn)
		e.Move(SLJIT_MOV32, SLJIT_S3, 0, REG(D(i.from.reg)));
	else if (i.from.mode == Mode::Imm)
		e.Constant(SLJIT_S3, static_cast<uint32_t>(i.from.disp));
	else
	{
		e.Mark(i, index);
		e.Address(i.from, i.size, { -1, 0 });
		e.Access(i.size, false);
	}
}

void EmitMul(Emitter& e, const Insn& i, uint32_t index)
{
	sljit_compiler* const c = e.c;
	const unsigned dl = (i.op >> 12) & 7;
	Fetch(e, i, index);
	e.Commit(Emitter::Advance(i.from, i.size));
	e.Move(Extend(i), SLJIT_R0, 0, SLJIT_S3, 0);
	e.Move(Extend(i), SLJIT_R1, 0, REG(D(dl)));
	sljit_emit_op2(c, SLJIT_MUL, SLJIT_R2, 0, SLJIT_R0, 0, SLJIT_R1, 0);
	e.Move(SLJIT_MOV32, REG(D(dl)), SLJIT_R2, 0);
	if (!(i.op & kWide))
	{
		// V: the product does not fit in 32 bits. A product of two words always fits, so V is 0 for MULx.W.
		if (i.writes & kV)
		{
			e.Move(i.op & kSigned ? SLJIT_MOV_S32 : SLJIT_MOV_U32, SLJIT_R3, 0, SLJIT_R2, 0);
			sljit_emit_op2u(c, SLJIT_SUB | SLJIT_SET_Z, SLJIT_R2, 0, SLJIT_R3, 0);
			e.StoreCondition(SLJIT_NOT_EQUAL, i.writes, kV, SR(v));
		}
		return e.TestFlags(SLJIT_R2, 4, i.writes & ~kV);
	}
	// the high half after the low one: it stays when both are one register
	sljit_emit_op2(c, SLJIT_LSHR, SLJIT_R3, 0, SLJIT_R2, 0, SLJIT_IMM, 32);
	e.Move(SLJIT_MOV32, REG(D(i.op & 7)), SLJIT_R3, 0);
	if (i.writes & kN)
	{
		sljit_emit_op2(c, SLJIT_LSHR, SLJIT_R3, 0, SLJIT_R2, 0, SLJIT_IMM, 63);
		e.StoreByte(SR(n), SLJIT_R3, 0);
	}
	if (i.writes & kZ)
	{
		sljit_emit_op2u(c, SLJIT_SUB | SLJIT_SET_Z, SLJIT_R2, 0, SLJIT_IMM, 0);
		e.StoreCondition(SLJIT_EQUAL, i.writes, kZ, SR(z));
	}
	e.ClearVC(i.writes);
}

// Division by zero and a quotient that does not fit are the interpreter's: the first is an exception, and the flags of
// the second depend on the CPU model
void EmitDiv(Emitter& e, const Insn& i, uint32_t index)
{
	sljit_compiler* const c = e.c;
	const unsigned dl = (i.op >> 12) & 7;
	const unsigned dh = i.op & 7;
	const bool sign = i.op & kSigned;
	Fetch(e, i, index);
	e.Move(Extend(i), SLJIT_R1, 0, SLJIT_S3, 0);
	sljit_jump* const nonzero = sljit_emit_cmp(c, SLJIT_NOT_EQUAL, SLJIT_R1, 0, SLJIT_IMM, 0);
	e.Interpret(i, index);
	sljit_set_label(nonzero, sljit_emit_label(c));
	if (i.op & kWide)
	{
		e.Move(SLJIT_MOV_U32, SLJIT_R0, 0, REG(D(dh)));
		sljit_emit_op2(c, SLJIT_SHL, SLJIT_R0, 0, SLJIT_R0, 0, SLJIT_IMM, 32);
		e.Move(SLJIT_MOV_U32, SLJIT_R2, 0, REG(D(dl)));
		sljit_emit_op2(c, SLJIT_OR, SLJIT_R0, 0, SLJIT_R0, 0, SLJIT_R2, 0);
		// the most negative value by -1 traps the host
		if (sign)
		{
			sljit_jump* const divisor = sljit_emit_cmp(c, SLJIT_NOT_EQUAL, SLJIT_R1, 0, SLJIT_IMM, -1);
			sljit_jump* const dividend = sljit_emit_cmp(c, SLJIT_NOT_EQUAL, SLJIT_R0, 0, SLJIT_IMM,
				static_cast<sljit_sw>(INT64_MIN));
			e.Interpret(i, index);
			sljit_label* const safe = sljit_emit_label(c);
			sljit_set_label(divisor, safe);
			sljit_set_label(dividend, safe);
		}
	}
	else
		e.Move(sign ? SLJIT_MOV_S32 : SLJIT_MOV_U32, SLJIT_R0, 0, REG(D(dl)));
	sljit_emit_op0(c, sign ? SLJIT_DIVMOD_SW : SLJIT_DIVMOD_UW);
	e.Move(Extend(i), SLJIT_R2, 0, SLJIT_R0, 0);
	sljit_jump* const fits = sljit_emit_cmp(c, SLJIT_EQUAL, SLJIT_R2, 0, SLJIT_R0, 0);
	e.Interpret(i, index);
	sljit_set_label(fits, sljit_emit_label(c));
	e.Commit(Emitter::Advance(i.from, i.size));
	if (i.size == 2)
	{
		sljit_emit_op2(c, SLJIT_SHL32, SLJIT_R1, 0, SLJIT_R1, 0, SLJIT_IMM, 16);
		e.Move(SLJIT_MOV32_U16, SLJIT_R2, 0, SLJIT_R0, 0);
		sljit_emit_op2(c, SLJIT_OR32, SLJIT_R2, 0, SLJIT_R2, 0, SLJIT_R1, 0);
		e.Move(SLJIT_MOV32, REG(D(dl)), SLJIT_R2, 0);
	}
	else
	{
		// the quotient after the remainder: it stays when both are one register
		e.Move(SLJIT_MOV32, REG(D(dh)), SLJIT_R1, 0);
		e.Move(SLJIT_MOV32, REG(D(dl)), SLJIT_R0, 0);
	}
	e.TestFlags(SLJIT_R0, i.size, i.writes);
}
}

bool DecodeMuldiv(Source& s, uint32_t pc, uint32_t& off, uint16_t w, Insn& i)
{
	const unsigned line = w >> 12;
	bool divide;
	if ((line == 0x8 || line == 0xC) && (w & 0x00C0) == 0x00C0)
	{
		divide = line == 0x8;
		i.size = 2;
		i.op = ((w >> 9) & 7) << 12 | (w & 0x0100 ? kSigned : 0);
	}
	else if ((w & 0xFF80) == 0x4C00)
	{
		divide = w & 0x0040;
		i.size = 4;
		uint16_t ext;
		if (!s.Next(off, ext))
			return false;
		i.op = ext;
	}
	else
		return false;
	if (!DecodeEa(s, pc, off, (w >> 3) & 7, w & 7, i.size, kAll12 & ~Bit(1, 0), i.from))
		return false;
	i.emit = divide ? EmitDiv : EmitMul;
	i.writes = kNZVC;
	// a division can leave the block
	i.reads = divide ? kAll : 0;
	i.loads = InMemory(i.from);
	return true;
}
}
