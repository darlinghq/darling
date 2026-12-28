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

// BTST, BCHG, BCLR, BSET, Scc, TAS, EXT, EXTB, SWAP and EXG

#include "emu_m68k_jit_emit.h"

namespace m68k_jit
{
namespace
{
// the bit operations, as bits 6 and 7 of the opcode number them
enum { kTest, kChange, kClear, kSet };

void EmitScc(Emitter& e, const Insn& i, uint32_t index)
{
	const unsigned cc = (i.opcode >> 8) & 15;
	// ST is cc 0 and SF cc 1; the others start at 0 and become 0xFF when they hold
	e.Constant(SLJIT_S3, cc ? 0 : 0xFF);
	if (cc >= 2)
	{
		sljit_jump* const fails = e.UnlessCondition(cc);
		e.Constant(SLJIT_S3, 0xFF);
		sljit_set_label(fails, sljit_emit_label(e.c));
	}
	if (i.to.mode == Mode::Dn)
		return e.Move(SLJIT_MOV_U8, REG(D(i.to.reg)), SLJIT_S3, 0);
	// the 68020 does not read the byte first
	e.Mark(i, index);
	e.Address(i.to, 1, { -1, 0 });
	e.Access(1, true);
	e.Commit(Emitter::Advance(i.to, 1));
	e.CheckStore(i, index, 1);
}

// The operand is in S4, the selected bit in S5 and what is written back in S3. `from` is the bit number, `op` the
// operation and `size` 4 for a data register and 1 for a byte. TAS is BSET #7 of a byte with N and Z of what was there.
void EmitBit(Emitter& e, const Insn& i, uint32_t index)
{
	sljit_compiler* const c = e.c;
	if (i.loads)
	{
		e.Mark(i, index);
		e.Address(i.to, 1, { -1, 0 });
		e.Access(1, false);
		e.Move(SLJIT_MOV32, SLJIT_S4, 0, SLJIT_S3, 0);
	}
	else if (i.to.mode == Mode::Dn)
		e.Move(SLJIT_MOV32, SLJIT_S4, 0, REG(D(i.to.reg)));
	else
		e.Constant(SLJIT_S4, static_cast<uint32_t>(i.to.disp));
	const uint32_t last = 8 * i.size - 1;
	if (i.from.mode == Mode::Imm)
		e.Constant(SLJIT_S5, 1u << (i.from.disp & last));
	else
	{
		sljit_emit_op2(c, SLJIT_AND32, SLJIT_R0, 0, REG(D(i.from.reg)), SLJIT_IMM, last);
		sljit_emit_op2(c, SLJIT_SHL32, SLJIT_S5, 0, SLJIT_IMM, 1, SLJIT_R0, 0);
	}
	if (i.op != kTest)
	{
		if (i.op == kClear)
		{
			sljit_emit_op2(c, SLJIT_XOR32, SLJIT_R0, 0, SLJIT_S5, 0, SLJIT_IMM, -1);
			sljit_emit_op2(c, SLJIT_AND32, SLJIT_S3, 0, SLJIT_S4, 0, SLJIT_R0, 0);
		}
		else
			sljit_emit_op2(c, i.op == kSet ? SLJIT_OR32 : SLJIT_XOR32, SLJIT_S3, 0, SLJIT_S4, 0, SLJIT_S5, 0);
		if (i.stores)
			e.Access(1, true);
		else
			e.Move(SLJIT_MOV32, REG(D(i.to.reg)), SLJIT_S3, 0);
	}
	e.Commit(Emitter::Advance(i.to, 1));
	if ((i.opcode & 0xFFC0) == 0x4AC0)
		e.TestFlags(SLJIT_S4, 1, i.writes);
	else if (i.writes & kZ)
	{
		sljit_emit_op2u(c, SLJIT_AND32 | SLJIT_SET_Z, SLJIT_S4, 0, SLJIT_S5, 0);
		e.StoreCondition(SLJIT_EQUAL, i.writes, kZ, SR(z));
	}
	if (i.stores)
		e.CheckStore(i, index, 1);
}

// EXT, EXTB and SWAP: `op` loads the part of the register that the result of `size` bytes is made of
void EmitExtend(Emitter& e, const Insn& i, uint32_t)
{
	const sljit_sw dn = D(i.opcode & 7);
	e.Move(i.op, SLJIT_R0, 0, REG(dn));
	if (i.value)
		sljit_emit_op2(e.c, SLJIT_ROTL32, SLJIT_R0, 0, SLJIT_R0, 0, SLJIT_IMM, 16);
	e.Move(i.size == 2 ? SLJIT_MOV_U16 : SLJIT_MOV32, REG(dn), SLJIT_R0, 0);
	e.TestFlags(SLJIT_R0, i.size, i.writes);
}

// `op` and `value` are where the two registers are
void EmitExg(Emitter& e, const Insn& i, uint32_t)
{
	e.Move(SLJIT_MOV32, SLJIT_R0, 0, REG(i.op));
	e.Move(SLJIT_MOV32, SLJIT_R1, 0, REG(i.value));
	e.Move(SLJIT_MOV32, REG(i.op), SLJIT_R1, 0);
	e.Move(SLJIT_MOV32, REG(i.value), SLJIT_R0, 0);
}

// BTST, BCHG, BCLR and BSET, with the bit number in a register or in the extension word before the operand's
bool DecodeBit(Source& s, uint32_t pc, uint32_t& off, uint16_t w, Insn& i)
{
	const unsigned mode = (w >> 3) & 7;
	const bool dynamic = w & 0x0100;
	i.from = { Mode::Dn, static_cast<int8_t>((w >> 9) & 7), -1, false, 0, 0 };
	if (!dynamic)
	{
		uint16_t number;
		if (!s.Next(off, number))
			return false;
		i.from = { Mode::Imm, 0, -1, false, 0, number };
	}
	i.emit = EmitBit;
	i.op = (w >> 6) & 3;
	i.size = mode ? 1 : 4;
	i.writes = kZ;
	// BTST also reads pc-relative operands and, with a register, an immediate one
	const unsigned any = kAll12 & ~Bit(1, 0) & (dynamic ? kAll12 : ~Bit(7, 4));
	if (!DecodeEa(s, pc, off, mode, w & 7, 1, i.op == kTest ? any : kDataAlterable, i.to))
		return false;
	i.loads = InMemory(i.to);
	i.stores = i.loads && i.op != kTest;
	return true;
}

// EXT.W, EXT.L, EXTB.L and SWAP
bool DecodeExtend(uint16_t w, Insn& i)
{
	static const struct { uint16_t opcode; uint8_t size; sljit_s32 load; bool swap; } forms[] = {
		{ 0x4880, 2, SLJIT_MOV32_S8, false },
		{ 0x48C0, 4, SLJIT_MOV32_S16, false },
		{ 0x49C0, 4, SLJIT_MOV32_S8, false },
		{ 0x4840, 4, SLJIT_MOV32, true },
	};
	for (const auto& form : forms)
		if ((w & 0xFFF8) == form.opcode)
		{
			i.emit = EmitExtend;
			i.size = form.size;
			i.op = form.load;
			i.value = form.swap;
			i.writes = kNZVC;
			return true;
		}
	return false;
}

bool DecodeExg(uint16_t w, Insn& i)
{
	const unsigned form = w & 0xF1F8;
	if (form != 0xC140 && form != 0xC148 && form != 0xC188)
		return false;
	const unsigned high = (w >> 9) & 7;
	const unsigned low = w & 7;
	i.emit = EmitExg;
	i.op = static_cast<int32_t>(form == 0xC148 ? A(high) : D(high));
	i.value = static_cast<int32_t>(form == 0xC140 ? D(low) : A(low));
	return true;
}
}

bool DecodeBits(Source& s, uint32_t pc, uint32_t& off, uint16_t w, Insn& i)
{
	const unsigned mode = (w >> 3) & 7;
	// with An as the operand, which DecodeEa refuses, the register forms are MOVEP
	if ((w & 0xF100) == 0x0100 || (w & 0xFF00) == 0x0800)
		return DecodeBit(s, pc, off, w, i);
	const bool scc = (w & 0xF0C0) == 0x50C0;
	if (scc || (w & 0xFFC0) == 0x4AC0)
	{
		i.emit = scc ? EmitScc : EmitBit;
		i.size = 1;
		if (scc)
			i.reads = ConditionReads((w >> 8) & 15);
		else
		{
			i.from = { Mode::Imm, 0, -1, false, 0, 7 };
			i.op = kSet;
			i.writes = kNZVC;
		}
		// neither DBcc nor TRAPcc nor ILLEGAL: their operands are not data alterable
		if (!DecodeEa(s, pc, off, mode, w & 7, 1, kDataAlterable, i.to))
			return false;
		i.stores = InMemory(i.to);
		i.loads = i.stores && !scc;
		return true;
	}
	return DecodeExtend(w, i) || DecodeExg(w, i);
}
}
