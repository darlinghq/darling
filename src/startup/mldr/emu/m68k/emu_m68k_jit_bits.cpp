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

// Scc Dn, EXT, EXTB, SWAP and EXG

#include "emu_m68k_jit_emit.h"

namespace m68k_jit
{
namespace
{
void EmitScc(Emitter& e, const Insn& i, uint32_t)
{
	const unsigned cc = (i.opcode >> 8) & 15;
	const sljit_sw dn = D(i.opcode & 7);
	// ST and SF
	if (cc < 2)
		return e.Move(SLJIT_MOV_U8, REG(dn), SLJIT_IMM, cc ? 0 : 0xFF);
	sljit_compiler* const c = e.c;
	sljit_jump* const fails = e.UnlessCondition(cc);
	e.Move(SLJIT_MOV_U8, REG(dn), SLJIT_IMM, 0xFF);
	sljit_jump* const done = sljit_emit_jump(c, SLJIT_JUMP);
	sljit_set_label(fails, sljit_emit_label(c));
	e.Move(SLJIT_MOV_U8, REG(dn), SLJIT_IMM, 0);
	sljit_set_label(done, sljit_emit_label(c));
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

bool DecodeBits(Source&, uint32_t, uint32_t&, uint16_t w, Insn& i)
{
	if ((w & 0xF0F8) == 0x50C0)
	{
		i.emit = EmitScc;
		i.reads = ConditionReads((w >> 8) & 15);
		return true;
	}
	return DecodeExtend(w, i) || DecodeExg(w, i);
}
}
