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

// ADDX, SUBX, NEGX, ABCD, SBCD, NBCD, PACK and UNPK

#include "emu_m68k_jit_emit.h"

namespace m68k_jit
{
namespace
{
enum : int32_t { kAdd, kSub, kAbcd, kSbcd };

// Moira's bcd() (MoiraALU_cpp.h) on the models compiled here, where V is clear: the result byte, and X in bit 8
uint32_t Abcd(uint32_t src, uint32_t dst, uint32_t x)
{
	uint32_t result = src + dst + x;
	if ((src & 0x0F) + (dst & 0x0F) + x > 9)
		result += 0x06;
	const bool carry = (result & 0x3F0) > 0x90;
	if (carry)
		result += 0x60;
	return (result & 0xFF) | carry << 8;
}

uint32_t Sbcd(uint32_t src, uint32_t dst, uint32_t x)
{
	uint32_t result = dst - src - x;
	if ((dst & 0x0F) < (src & 0x0F) + x)
		result -= 0x06;
	const bool borrow = (result & 0x300) > 0xFF;
	if ((dst - src - x) & 0x100)
		result -= 0x60;
	return (result & 0xFF) | borrow << 8;
}

sljit_s32 MoveOf(unsigned size)
{
	return size == 1 ? SLJIT_MOV_U8 : size == 2 ? SLJIT_MOV_U16 : SLJIT_MOV_U32;
}

void StoreBit(Emitter& e, unsigned bit, sljit_sw off, uint8_t also = 0, sljit_sw also_off = 0)
{
	sljit_emit_op2(e.c, SLJIT_LSHR, SLJIT_R0, 0, SLJIT_R0, 0, SLJIT_IMM, bit);
	sljit_emit_op2(e.c, SLJIT_AND, SLJIT_R0, 0, SLJIT_R0, 0, SLJIT_IMM, 1);
	e.StoreByte(off, SLJIT_R0, 0);
	if (also)
		e.StoreByte(also_off, SLJIT_R0, 0);
}

// From the source in S4, the destination in S5 and the 64-bit result in S3, whose bit 8 * size is the carry or borrow.
// Z is only ever cleared.
void Flags(Emitter& e, const Insn& i)
{
	sljit_compiler* const c = e.c;
	const unsigned bits = 8 * i.size;
	if (i.writes & (kC | kX))
	{
		e.Move(SLJIT_MOV, SLJIT_R0, 0, SLJIT_S3, 0);
		if (i.writes & kC)
			StoreBit(e, bits, SR(c), i.writes & kX, SR(x));
		else
			StoreBit(e, bits, SR(x));
	}
	if (i.writes & kN)
	{
		e.Move(SLJIT_MOV, SLJIT_R0, 0, SLJIT_S3, 0);
		StoreBit(e, bits - 1, SR(n));
	}
	if (i.writes & kV)
	{
		if (i.op >= kAbcd)
			e.StoreByte(SR(v), SLJIT_IMM, 0);
		else
		{
			sljit_emit_op2(c, SLJIT_XOR, SLJIT_R0, 0, SLJIT_S4, 0, i.op == kAdd ? SLJIT_S3 : SLJIT_S5, 0);
			sljit_emit_op2(c, SLJIT_XOR, SLJIT_R1, 0, SLJIT_S5, 0, SLJIT_S3, 0);
			sljit_emit_op2(c, SLJIT_AND, SLJIT_R0, 0, SLJIT_R0, 0, SLJIT_R1, 0);
			StoreBit(e, bits - 1, SR(v));
		}
	}
	if (i.writes & kZ)
	{
		sljit_emit_op2u(c, SLJIT_AND32 | SLJIT_SET_Z, SLJIT_S3, 0, SLJIT_IMM,
			static_cast<sljit_s32>(UINT32_MAX >> (32 - bits)));
		sljit_jump* const zero = sljit_emit_jump(c, SLJIT_ZERO);
		e.StoreByte(SR(z), SLJIT_IMM, 0);
		sljit_set_label(zero, sljit_emit_label(c));
	}
}

// S3 = the destination in S5 op the source in S4 op X
void Operate(Emitter& e, const Insn& i)
{
	sljit_compiler* const c = e.c;
	if (i.op >= kAbcd)
	{
		e.Move(SLJIT_MOV32, SLJIT_R0, 0, SLJIT_S4, 0);
		e.Move(SLJIT_MOV32, SLJIT_R1, 0, SLJIT_S5, 0);
		e.Move(SLJIT_MOV_U8, SLJIT_R2, 0, REG(SR(x)));
		sljit_emit_icall(c, SLJIT_CALL, SLJIT_ARGS3(32, 32, 32, 32), SLJIT_IMM,
			i.op == kAbcd ? SLJIT_FUNC_ADDR(Abcd) : SLJIT_FUNC_ADDR(Sbcd));
		e.Move(SLJIT_MOV_U32, SLJIT_S3, 0, SLJIT_R0, 0);
		return;
	}
	const sljit_s32 op = i.op == kAdd ? SLJIT_ADD : SLJIT_SUB;
	e.Move(SLJIT_MOV_U8, SLJIT_R0, 0, REG(SR(x)));
	sljit_emit_op2(c, op, SLJIT_S3, 0, SLJIT_S5, 0, SLJIT_S4, 0);
	sljit_emit_op2(c, op, SLJIT_S3, 0, SLJIT_S3, 0, SLJIT_R0, 0);
}

// Dx,Dy, -(Ax),-(Ay), and with `value` set NEGX and NBCD, whose one operand is the source and takes the result of 0 - it
void EmitExtended(Emitter& e, const Insn& i, uint32_t index)
{
	const bool unary = i.value;
	const bool memory = InMemory(i.to);
	const sljit_s32 mov = MoveOf(i.size);
	const sljit_s32 operand = unary ? SLJIT_S4 : SLJIT_S5;
	Pending source { -1, 0 };
	if (memory)
		e.Mark(i, index);
	if (unary)
		e.Move(SLJIT_MOV, SLJIT_S5, 0, SLJIT_IMM, 0);
	else if (memory)
	{
		e.Address(i.from, i.size, source);
		e.Access(i.size, false);
		e.Move(mov, SLJIT_S4, 0, SLJIT_S3, 0);
		source = Emitter::Advance(i.from, i.size);
	}
	else
		e.Move(mov, SLJIT_S4, 0, REG(D(i.from.reg)));
	if (memory)
	{
		e.Address(i.to, i.size, source);
		e.OnePage(i, index, i.size);
		e.Access(i.size, false);
		e.Move(mov, operand, 0, SLJIT_S3, 0);
	}
	else
		e.Move(mov, operand, 0, REG(D(i.to.reg)));
	Operate(e, i);
	if (memory)
	{
		e.Access(i.size, true);
		e.Commit(source);
		e.Commit(Emitter::Advance(i.to, i.size));
	}
	else
		e.Move(mov, REG(D(i.to.reg)), SLJIT_S3, 0);
	Flags(e, i);
	if (memory)
		e.CheckStore(i, index, i.size);
}

// PACK and UNPK; `value` is the adjustment
void EmitPack(Emitter& e, const Insn& i, uint32_t index)
{
	sljit_compiler* const c = e.c;
	const bool pack = i.op;
	const bool memory = InMemory(i.to);
	const unsigned size = pack ? 1 : 2;
	Pending source { -1, 0 };
	if (!memory)
		e.Move(SLJIT_MOV32, SLJIT_S4, 0, REG(D(i.from.reg)));
	else
	{
		e.Mark(i, index);
		if (pack)
		{
			// Moira reads two bytes, taking 1 off the register for each, A7 too: the word at -2
			e.Address({ Mode::Mem, i.from.reg, -1, false, 0, -2 }, 2, source);
			e.Access(2, false);
			e.Move(SLJIT_MOV_U16, SLJIT_S4, 0, SLJIT_S3, 0);
			source = { i.from.reg, -2 };
		}
		else
		{
			e.Address(i.from, 1, source);
			e.Access(1, false);
			e.Move(SLJIT_MOV_U8, SLJIT_S4, 0, SLJIT_S3, 0);
			source = Emitter::Advance(i.from, 1);
		}
	}
	// S3 = the result
	if (pack)
	{
		e.Add(SLJIT_S4, i.value);
		sljit_emit_op2(c, SLJIT_LSHR32, SLJIT_R0, 0, SLJIT_S4, 0, SLJIT_IMM, 4);
		sljit_emit_op2(c, SLJIT_AND32, SLJIT_R0, 0, SLJIT_R0, 0, SLJIT_IMM, 0xF0);
		sljit_emit_op2(c, SLJIT_AND32, SLJIT_S3, 0, SLJIT_S4, 0, SLJIT_IMM, 0x0F);
		sljit_emit_op2(c, SLJIT_OR32, SLJIT_S3, 0, SLJIT_S3, 0, SLJIT_R0, 0);
	}
	else
	{
		sljit_emit_op2(c, SLJIT_SHL32, SLJIT_R0, 0, SLJIT_S4, 0, SLJIT_IMM, 4);
		sljit_emit_op2(c, SLJIT_AND32, SLJIT_R0, 0, SLJIT_R0, 0, SLJIT_IMM, 0x0F00);
		sljit_emit_op2(c, SLJIT_AND32, SLJIT_S3, 0, SLJIT_S4, 0, SLJIT_IMM, 0x0F);
		sljit_emit_op2(c, SLJIT_OR32, SLJIT_S3, 0, SLJIT_S3, 0, SLJIT_R0, 0);
		e.Add(SLJIT_S3, i.value);
	}
	if (!memory)
		return e.Move(MoveOf(size), REG(D(i.to.reg)), SLJIT_S3, 0);
	e.Address(i.to, size, source);
	e.OnePage(i, index, size);
	e.Access(size, true);
	e.Commit(source);
	e.Commit(Emitter::Advance(i.to, size));
	e.CheckStore(i, index, size);
}

struct Form
{
	uint16_t mask;
	uint16_t match;
	int32_t op;
	bool unary;
};

constexpr Form kForms[] = {
	{ 0xF130, 0xD100, kAdd, false },    // ADDX
	{ 0xF130, 0x9100, kSub, false },    // SUBX
	{ 0xF1F0, 0xC100, kAbcd, false },
	{ 0xF1F0, 0x8100, kSbcd, false },
	{ 0xFF00, 0x4000, kSub, true },     // NEGX
	{ 0xFFC0, 0x4800, kSbcd, true },    // NBCD
};

Ea Register(Mode mode, unsigned reg)
{
	return { mode, static_cast<int8_t>(reg), -1, false, 0, 0 };
}
}

bool DecodeExtended(Source& s, uint32_t pc, uint32_t& off, uint16_t w, Insn& i)
{
	const unsigned low = w & 7;
	const unsigned high = (w >> 9) & 7;
	const Mode mode = w & 8 ? Mode::PreDec : Mode::Dn;
	if ((w & 0xF1F0) == 0x8140 || (w & 0xF1F0) == 0x8180)
	{
		uint16_t adjustment;
		if (!s.Next(off, adjustment))
			return false;
		i.emit = EmitPack;
		i.op = (w & 0xF1F0) == 0x8140;
		i.value = adjustment;
		i.from = Register(mode, low);
		i.to = Register(mode, high);
		i.loads = i.stores = mode == Mode::PreDec;
		return true;
	}
	const unsigned bits = (w >> 6) & 3;
	for (const Form& form : kForms)
	{
		if ((w & form.mask) != form.match || bits == 3)
			continue;
		i.emit = EmitExtended;
		i.op = form.op;
		i.value = form.unary;
		i.size = static_cast<uint8_t>(1u << bits);
		i.reads = kX | kZ;
		i.writes = kAll;
		if (!form.unary)
		{
			i.from = Register(mode, low);
			i.to = Register(mode, high);
		}
		else if (!DecodeEa(s, pc, off, (w >> 3) & 7, low, i.size, kDataAlterable, i.to))
			return false;
		i.loads = i.stores = InMemory(i.to);
		// with a 24-bit address mask they pass 400 bytes of host code
		i.weight = i.stores ? 2 : 1;
		return true;
	}
	return false;
}
}
