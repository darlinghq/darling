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

// Scc Dn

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
}

bool DecodeBits(Source&, uint32_t, uint32_t&, uint16_t w, Insn& i)
{
	if ((w & 0xF0F8) != 0x50C0)
		return false;
	i.emit = EmitScc;
	i.reads = ConditionReads((w >> 8) & 15);
	return true;
}
}
