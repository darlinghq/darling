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

// BRA, Bcc and DBcc with 8 and 16-bit displacements

#include "emu_m68k_jit_emit.h"

namespace m68k_jit
{
namespace
{
void EmitBcc(Emitter& e, const Insn& i, uint32_t index)
{
	const unsigned cc = (i.opcode >> 8) & 15;
	sljit_compiler* const c = e.c;
	sljit_jump* const not_taken = cc ? e.UnlessCondition(cc) : nullptr;
	e.Take(i, index, [] {});
	if (not_taken)
		sljit_set_label(not_taken, sljit_emit_label(c));
}

void EmitDbcc(Emitter& e, const Insn& i, uint32_t index)
{
	const unsigned cc = (i.opcode >> 8) & 15;
	const unsigned dn = i.opcode & 7;
	// DBT never branches
	if (cc == 0)
		return;
	sljit_compiler* const c = e.c;
	sljit_jump* const holds = cc > 1 ? e.UnlessCondition(cc ^ 1) : nullptr;
	e.Move(SLJIT_MOV_U16, SLJIT_R0, 0, REG(D(dn)));
	sljit_jump* const expired = sljit_emit_cmp(c, SLJIT_EQUAL, SLJIT_R0, 0, SLJIT_IMM, 0);
	e.Take(i, index, [&] {
		sljit_emit_op2(c, SLJIT_SUB, SLJIT_R0, 0, SLJIT_R0, 0, SLJIT_IMM, 1);
		e.Move(SLJIT_MOV_U16, REG(D(dn)), SLJIT_R0, 0);
	});
	sljit_set_label(expired, sljit_emit_label(c));
	e.Move(SLJIT_MOV_U16, REG(D(dn)), SLJIT_IMM, 0xFFFF);
	if (holds)
		sljit_set_label(holds, sljit_emit_label(c));
}
}

// `value` of the Insn is the target's offset from the block's start
bool DecodeBranch(Source& s, uint32_t, uint32_t& off, uint16_t w, Insn& i)
{
	const unsigned cc = (w >> 8) & 15;
	const bool dbcc = (w & 0xF0F8) == 0x50C8;
	// without BSR and the 32-bit displacement
	if (!dbcc && ((w & 0xF000) != 0x6000 || cc == 1 || (w & 0xFF) == 0xFF))
		return false;
	int32_t disp = static_cast<int8_t>(w);
	if (dbcc || !(w & 0xFF))
	{
		uint16_t ext;
		if (!s.Next(off, ext))
			return false;
		disp = static_cast<int16_t>(ext);
	}
	i.value = i.off + 2 + disp;
	// a branch to an odd address is left to the interpreter
	if (i.value & 1)
		return false;
	i.emit = dbcc ? EmitDbcc : EmitBcc;
	// taken, it leaves the block
	i.reads = kAll;
	i.ends = !dbcc && cc == 0;
	return true;
}
}
