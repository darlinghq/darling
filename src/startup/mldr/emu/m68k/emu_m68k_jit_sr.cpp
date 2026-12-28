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

// MOVE <ea>,SR

#include "emu_m68k_jit_emit.h"

namespace m68k_jit
{
namespace
{
// Moira's execMoveToSr, but for the trace of the T0 bit: no block is entered with it set
void EmitMoveToSr(Emitter& e, const Insn& i, uint32_t index)
{
	sljit_compiler* const c = e.c;
	// user mode: the privilege violation is the interpreter's
	e.Move(SLJIT_MOV_U8, SLJIT_R0, 0, REG(SR(s)));
	sljit_jump* const supervisor = sljit_emit_cmp(c, SLJIT_NOT_EQUAL, SLJIT_R0, 0, SLJIT_IMM, 0);
	e.Interpret(i, index);
	sljit_set_label(supervisor, sljit_emit_label(c));
	if (i.from.mode == Mode::Dn)
		e.Move(SLJIT_MOV32, SLJIT_S3, 0, REG(D(i.from.reg)));
	else if (i.from.mode == Mode::Imm)
		e.Constant(SLJIT_S3, static_cast<uint32_t>(i.from.disp));
	else
	{
		e.Mark(i, index);
		e.Address(i.from, 2, { -1, 0 });
		e.Access(2, false);
		// before SetSr, which can exchange A7
		e.Commit(Emitter::Advance(i.from, 2));
	}
	e.Move(SLJIT_MOV_P, SLJIT_R0, 0, ST(engine));
	e.Move(SLJIT_MOV32, SLJIT_R1, 0, SLJIT_S3, 0);
	sljit_emit_icall(c, SLJIT_CALL, SLJIT_ARGS2(32, P, 32), SLJIT_IMM, SLJIT_FUNC_ADDR(SetSr));
	sljit_jump* const goes_on = sljit_emit_cmp(c, SLJIT_NOT_EQUAL | SLJIT_32, SLJIT_R0, 0, SLJIT_IMM, 0);
	e.Spend(index + 1);
	e.Leave(e.start + i.next);
	sljit_set_label(goes_on, sljit_emit_label(c));
}
}

bool DecodeSr(Source& s, uint32_t pc, uint32_t& off, uint16_t w, Insn& i)
{
	// every operand but An
	if ((w & 0xFFC0) != 0x46C0 || !DecodeEa(s, pc, off, (w >> 3) & 7, w & 7, 2, kAll12 & ~Bit(1, 0), i.from))
		return false;
	i.emit = EmitMoveToSr;
	// it can leave the block, with the SR from before it in user mode
	i.reads = kAll;
	i.loads = InMemory(i.from);
	return true;
}
}
