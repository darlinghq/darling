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

// ADD.L, SUB.L, CMP.L Dn,Dn, ADDQ.L, SUBQ.L #,Dn and ADDQ, SUBQ to memory

#include "emu_m68k_jit_emit.h"

namespace m68k_jit
{
namespace
{
// R2 = R0 op R1, and the flags of it. SLJIT gives Z and one other condition per operation, so C and V each take one more.
void Operate(Emitter& e, const Insn& i)
{
	sljit_compiler* const c = e.c;
	if (i.writes & (kC | kX))
	{
		sljit_emit_op2u(c, i.op | SLJIT_SET_CARRY, SLJIT_R0, 0, SLJIT_R1, 0);
		e.StoreCondition(SLJIT_CARRY, i.writes, kC, SR(c), kX, SR(x));
	}
	if (i.writes & kV)
	{
		sljit_emit_op2u(c, i.op | SLJIT_SET_OVERFLOW, SLJIT_R0, 0, SLJIT_R1, 0);
		e.StoreCondition(SLJIT_OVERFLOW, i.writes, kV, SR(v));
	}
	sljit_emit_op2(c, i.op | SLJIT_SET_Z, SLJIT_R2, 0, SLJIT_R0, 0, SLJIT_R1, 0);
	if (i.writes & kZ)
		e.StoreCondition(SLJIT_EQUAL, i.writes, kZ, SR(z));
	e.StoreSign(i.writes);
}

void EmitAlu(Emitter& e, const Insn& i, uint32_t)
{
	e.Move(SLJIT_MOV32, SLJIT_R0, 0, REG(D(i.to.reg)));
	if (i.from.mode == Mode::Imm)
		e.Move(SLJIT_MOV32, SLJIT_R1, 0, SLJIT_IMM, i.from.disp);
	else
		e.Move(SLJIT_MOV32, SLJIT_R1, 0, REG(D(i.from.reg)));
	Operate(e, i);
	if (i.value)
		e.Move(SLJIT_MOV32, REG(D(i.to.reg)), SLJIT_R2, 0);
}

// ADDQ and SUBQ to memory: S4 keeps what was there, for the flags
void EmitQuickMemory(Emitter& e, const Insn& i, uint32_t index)
{
	sljit_compiler* const c = e.c;
	e.Mark(i, index);
	e.Address(i.to, i.size, { -1, 0 });
	e.OnePage(i, index, i.size);
	e.Access(i.size, false);
	e.Move(SLJIT_MOV32, SLJIT_S4, 0, SLJIT_S3, 0);
	sljit_emit_op2(c, i.op, SLJIT_S3, 0, SLJIT_S3, 0, SLJIT_IMM, i.from.disp);
	e.Access(i.size, true);
	e.Commit(Emitter::Advance(i.to, i.size));
	// the operands at the top of 32 bits, where the host's conditions are those of the guest's size
	const unsigned shift = 32 - 8 * i.size;
	sljit_emit_op2(c, SLJIT_SHL32, SLJIT_R0, 0, SLJIT_S4, 0, SLJIT_IMM, shift);
	e.Constant(SLJIT_R1, static_cast<uint32_t>(i.from.disp) << shift);
	Operate(e, i);
	e.CheckStore(i, index, i.size);
}
}

// `op` of the Insn is SLJIT_ADD32 or SLJIT_SUB32, and `value` whether the result is kept
bool DecodeArith(Source& s, uint32_t pc, uint32_t& off, uint16_t w, Insn& i)
{
	const unsigned mode = (w >> 3) & 7;
	if ((w & 0xF000) == 0x5000 && (w & 0xC0) != 0xC0 && mode >= 2)
	{
		const int32_t data = (w >> 9) & 7;
		i.emit = EmitQuickMemory;
		i.size = static_cast<uint8_t>(1u << ((w >> 6) & 3));
		i.op = w & 0x0100 ? SLJIT_SUB32 : SLJIT_ADD32;
		i.writes = kAll;
		i.loads = i.stores = true;
		i.from = { Mode::Imm, 0, -1, false, 0, data ? data : 8 };
		return DecodeEa(s, pc, off, mode, w & 7, i.size, kMemoryAlterable, i.to);
	}
	if ((w & 0xF1F8) != 0xD080 && (w & 0xF1F8) != 0x9080 && (w & 0xF1F8) != 0xB080 && (w & 0xF0F8) != 0x5080)
		return false;
	const bool quick = (w & 0xF000) == 0x5000;
	const bool cmp = (w & 0xF000) == 0xB000;
	const int8_t high = (w >> 9) & 7;
	const int8_t low = w & 7;
	i.emit = EmitAlu;
	i.size = 4;
	i.op = (quick ? !(w & 0x0100) : (w & 0xF000) == 0xD000) ? SLJIT_ADD32 : SLJIT_SUB32;
	i.writes = cmp ? kNZVC : kAll;
	i.value = !cmp;
	i.from = { Mode::Dn, low, -1, false, 0, 0 };
	i.to = { Mode::Dn, quick ? low : high, -1, false, 0, 0 };
	if (quick)
		i.from = { Mode::Imm, 0, -1, false, 0, high ? high : 8 };
	return true;
}
}
