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

// ASL, ASR, LSL, LSR, ROXL, ROXR, ROL, ROR of a data register and, by one, of a word in memory

#include "emu_m68k_jit_emit.h"

namespace m68k_jit
{
namespace
{
// `op` of the Insn is type * 2 + 1 for a shift to the left, with the type as the opcode has it
enum { kArithmetic, kLogical, kExtended, kRotate };

sljit_s32 ZeroExtend(unsigned size)
{
	return size == 1 ? SLJIT_MOV_U8 : size == 2 ? SLJIT_MOV_U16 : SLJIT_MOV_U32;
}

sljit_s32 SignExtend(unsigned size)
{
	return size == 1 ? SLJIT_MOV_S8 : size == 2 ? SLJIT_MOV_S16 : SLJIT_MOV_S32;
}

// Shifts S4, the zero-extended operand, by S5 places, 0 to 63, into the low bytes of S3, and leaves the new C in R3.
// The work is done in 64 bits, where no count needs a case of its own.
void Shift(Emitter& e, const Insn& i)
{
	sljit_compiler* const c = e.c;
	const int type = i.op >> 1;
	const bool left = i.op & 1;
	const unsigned bits = 8 * i.size;
	// each case leaves the new C in bit 0 of R3
	if (type == kRotate)
	{
		// a byte or word repeated over 32 bits rotates as it does by itself
		sljit_emit_op2(c, SLJIT_MUL32, SLJIT_R2, 0, SLJIT_S4, 0, SLJIT_IMM,
			i.size == 1 ? 0x01010101 : i.size == 2 ? 0x00010001 : 1);
		sljit_emit_op2(c, left ? SLJIT_ROTL32 : SLJIT_ROTR32, SLJIT_R2, 0, SLJIT_R2, 0, SLJIT_S5, 0);
		e.Move(SLJIT_MOV32, SLJIT_S3, 0, SLJIT_R2, 0);
		sljit_emit_op2(c, SLJIT_LSHR32, SLJIT_R3, 0, SLJIT_R2, 0, SLJIT_IMM, left ? 0 : 31);
		// no C after a count of 0
		sljit_emit_op2u(c, SLJIT_SUB | SLJIT_SET_Z, SLJIT_S5, 0, SLJIT_IMM, 0);
		sljit_emit_op_flags(c, SLJIT_MOV, SLJIT_R0, 0, SLJIT_NOT_EQUAL);
		sljit_emit_op2(c, SLJIT_AND, SLJIT_R3, 0, SLJIT_R3, 0, SLJIT_R0, 0);
	}
	else if (type == kExtended)
	{
		// X above the operand, rotated as one value of bits + 1
		// a count in the instruction is below bits + 1
		e.Move(SLJIT_MOV, SLJIT_R1, 0, SLJIT_S5, 0);
		if (i.from.mode == Mode::Dn)
		{
			e.Move(SLJIT_MOV, SLJIT_R0, 0, SLJIT_S5, 0);
			e.Move(SLJIT_MOV, SLJIT_R1, 0, SLJIT_IMM, bits + 1);
			sljit_emit_op0(c, SLJIT_DIVMOD_U32);
			e.Move(SLJIT_MOV_U32, SLJIT_R1, 0, SLJIT_R1, 0);
		}
		e.Move(SLJIT_MOV_U8, SLJIT_R0, 0, REG(SR(x)));
		sljit_emit_op2(c, SLJIT_SHL, SLJIT_R0, 0, SLJIT_R0, 0, SLJIT_IMM, bits);
		sljit_emit_op2(c, SLJIT_OR, SLJIT_R0, 0, SLJIT_R0, 0, SLJIT_S4, 0);
		sljit_emit_op2(c, left ? SLJIT_SHL : SLJIT_LSHR, SLJIT_R2, 0, SLJIT_R0, 0, SLJIT_R1, 0);
		sljit_emit_op2(c, SLJIT_SUB, SLJIT_R1, 0, SLJIT_IMM, bits + 1, SLJIT_R1, 0);
		sljit_emit_op2(c, left ? SLJIT_LSHR : SLJIT_SHL, SLJIT_R3, 0, SLJIT_R0, 0, SLJIT_R1, 0);
		sljit_emit_op2(c, SLJIT_OR, SLJIT_R2, 0, SLJIT_R2, 0, SLJIT_R3, 0);
		e.Move(SLJIT_MOV, SLJIT_S3, 0, SLJIT_R2, 0);
		sljit_emit_op2(c, SLJIT_LSHR, SLJIT_R3, 0, SLJIT_R2, 0, SLJIT_IMM, bits);
	}
	else if (left)
	{
		sljit_emit_op2(c, SLJIT_SHL, SLJIT_S3, 0, SLJIT_S4, 0, SLJIT_S5, 0);
		sljit_emit_op2(c, SLJIT_LSHR, SLJIT_R3, 0, SLJIT_S3, 0, SLJIT_IMM, bits);
	}
	else
	{
		// one place to the left first, so that the last bit shifted out ends up in bit 0
		const sljit_s32 shift = type == kArithmetic ? SLJIT_ASHR : SLJIT_LSHR;
		e.Move(type == kArithmetic ? SignExtend(i.size) : SLJIT_MOV, SLJIT_R0, 0, SLJIT_S4, 0);
		sljit_emit_op2(c, SLJIT_SHL, SLJIT_R2, 0, SLJIT_R0, 0, SLJIT_IMM, 1);
		sljit_emit_op2(c, shift, SLJIT_R3, 0, SLJIT_R2, 0, SLJIT_S5, 0);
		sljit_emit_op2(c, shift, SLJIT_S3, 0, SLJIT_R3, 0, SLJIT_IMM, 1);
	}
	sljit_emit_op2(c, SLJIT_AND, SLJIT_R3, 0, SLJIT_R3, 0, SLJIT_IMM, 1);
}

// The flags of `need` after Shift, from S3, S4 and the new C in `carry`
void Flags(Emitter& e, const Insn& i, uint8_t need, sljit_s32 carry)
{
	sljit_compiler* const c = e.c;
	const int type = i.op >> 1;
	const bool left = i.op & 1;
	if (need & kC)
		e.StoreByte(SR(c), carry, 0);
	if (need & kX)
	{
		// a count of 0 in a register leaves X
		sljit_jump* const zero = i.from.mode == Mode::Dn
			? sljit_emit_cmp(c, SLJIT_EQUAL, SLJIT_S5, 0, SLJIT_IMM, 0) : nullptr;
		e.StoreByte(SR(x), carry, 0);
		if (zero)
			sljit_set_label(zero, sljit_emit_label(c));
	}
	if (need & kV)
	{
		// ASL: the sign changed on the way if shifting the result back does not give the operand
		if (type == kArithmetic && left)
		{
			e.Move(SignExtend(i.size), SLJIT_R0, 0, SLJIT_S4, 0);
			e.Move(SignExtend(i.size), SLJIT_R1, 0, SLJIT_S3, 0);
			const bool fixed = i.from.mode == Mode::Imm;
			sljit_emit_op2(c, SLJIT_ASHR, SLJIT_R1, 0, SLJIT_R1, 0, fixed ? SLJIT_IMM : SLJIT_S5, fixed ? i.from.disp : 0);
			sljit_emit_op2u(c, SLJIT_SUB | SLJIT_SET_Z, SLJIT_R1, 0, SLJIT_R0, 0);
			e.StoreCondition(SLJIT_NOT_EQUAL, need, kV, SR(v));
		}
		else
			e.StoreByte(SR(v), SLJIT_IMM, 0);
	}
	e.TestFlags(SLJIT_S3, i.size, need & (kN | kZ));
}

void EmitRegister(Emitter& e, const Insn& i, uint32_t)
{
	if (i.from.mode == Mode::Imm)
		e.Move(SLJIT_MOV, SLJIT_S5, 0, SLJIT_IMM, i.from.disp);
	else
	{
		e.Move(SLJIT_MOV_U8, SLJIT_S5, 0, REG(D(i.from.reg)));
		sljit_emit_op2(e.c, SLJIT_AND, SLJIT_S5, 0, SLJIT_S5, 0, SLJIT_IMM, 63);
	}
	e.Move(ZeroExtend(i.size), SLJIT_S4, 0, REG(D(i.to.reg)));
	Shift(e, i);
	Flags(e, i, i.writes, SLJIT_R3);
	e.Move(ZeroExtend(i.size), REG(D(i.to.reg)), SLJIT_S3, 0);
}

// The flags follow the store, whose call clobbers R0 to R3
void EmitMemory(Emitter& e, const Insn& i, uint32_t index)
{
	e.Mark(i, index);
	e.Address(i.to, i.size, { -1, 0 });
	e.OnePage(i, index, i.size);
	e.Access(i.size, false);
	e.Move(SLJIT_MOV_U16, SLJIT_S4, 0, SLJIT_S3, 0);
	e.Move(SLJIT_MOV, SLJIT_S5, 0, SLJIT_IMM, 1);
	Shift(e, i);
	// S5 is free for C: the count is 1
	e.Move(SLJIT_MOV, SLJIT_S5, 0, SLJIT_R3, 0);
	e.Access(i.size, true);
	e.Commit(Emitter::Advance(i.to, i.size));
	Flags(e, i, i.writes, SLJIT_S5);
	e.CheckStore(i, index, i.size);
}
}

bool DecodeShift(Source& s, uint32_t pc, uint32_t& off, uint16_t w, Insn& i)
{
	if ((w & 0xF000) != 0xE000)
		return false;
	const bool memory = (w & 0xC0) == 0xC0;
	// with bit 11, the memory forms are the bit field instructions
	if (memory && (w & 0x0800))
		return false;
	const int type = (w >> (memory ? 9 : 3)) & 3;
	i.op = type * 2 + ((w >> 8) & 1);
	// ROL and ROR leave X; the others read it where they rotate through it or may leave it as it is
	i.writes = type == kRotate ? kNZVC : kAll;
	if (type == kExtended || (!memory && (w & 0x20) && type != kRotate))
		i.reads = kX;
	if (memory)
	{
		i.emit = EmitMemory;
		// up to 456 bytes of host code
		i.weight = 2;
		i.size = 2;
		i.from = { Mode::Imm, 0, -1, false, 0, 1 };
		i.loads = i.stores = true;
		return DecodeEa(s, pc, off, (w >> 3) & 7, w & 7, i.size, kMemoryAlterable, i.to);
	}
	i.emit = EmitRegister;
	i.size = static_cast<uint8_t>(1u << ((w >> 6) & 3));
	const int8_t field = (w >> 9) & 7;
	if (w & 0x20)
		i.from = { Mode::Dn, field, -1, false, 0, 0 };
	else
		i.from = { Mode::Imm, 0, -1, false, 0, field ? field : 8 };
	i.to = { Mode::Dn, static_cast<int8_t>(w & 7), -1, false, 0, 0 };
	return true;
}
}
