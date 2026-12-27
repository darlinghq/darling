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

// JMP, JSR, BSR, RTS, RTD and RTR. Each ends its block, so a push that changes the block's source is seen at the next entry.

#include "emu_m68k_jit_emit.h"

namespace m68k_jit
{
// emu_m68k_jit_branch.cpp
bool DecodeDisplacement(Source& s, uint32_t& off, uint8_t low, Insn& i);

namespace
{
enum : uint16_t { kRtd = 0x4E74, kRts = 0x4E75, kRtr = 0x4E77 };

// JMP, JSR and BSR: the target is `from`, or for BSR `value` bytes from the block's start; `stores` pushes
void EmitJump(Emitter& e, const Insn& i, uint32_t index)
{
	e.Mark(i, index);
	if (i.from.mode == Mode::None)
		e.Constant(SLJIT_S4, e.start + static_cast<uint32_t>(i.value));
	else
	{
		// before the push, which moves A7
		e.Address(i.from, 4, { -1, 0 });
		e.Move(SLJIT_MOV32, SLJIT_S4, 0, SLJIT_S2, 0);
	}
	e.CheckTarget(i, index);
	if (i.stores)
	{
		const Ea push { Mode::PreDec, 7, -1, false, 0, 0 };
		e.Address(push, 4, { -1, 0 });
		e.Constant(SLJIT_S3, e.start + i.next);
		e.Access(4, true);
		e.Commit(Emitter::Advance(push, 4));
	}
	e.Jump(index);
}

// RTS, RTD and RTR: `value` is what they add to A7
void EmitReturn(Emitter& e, const Insn& i, uint32_t index)
{
	const bool ccr = i.opcode == kRtr;
	const Ea top { Mode::Mem, 7, -1, false, 0, 0 };
	const Ea address { Mode::Mem, 7, -1, false, 0, ccr ? 2 : 0 };
	e.Mark(i, index);
	if (ccr)
	{
		e.Address(top, 2, { -1, 0 });
		e.Access(2, false);
		e.Move(SLJIT_MOV32, SLJIT_S5, 0, SLJIT_S3, 0);
	}
	e.Address(address, 4, { -1, 0 });
	e.Access(4, false);
	e.Move(SLJIT_MOV32, SLJIT_S4, 0, SLJIT_S3, 0);
	e.CheckTarget(i, index);
	if (ccr)
	{
		// from bit 0 on
		const sljit_sw flags[] = { SR(c), SR(v), SR(z), SR(n), SR(x) };
		for (int bit = 0; bit < 5; bit++)
		{
			sljit_emit_op2(e.c, SLJIT_LSHR32, SLJIT_R0, 0, SLJIT_S5, 0, SLJIT_IMM, bit);
			sljit_emit_op2(e.c, SLJIT_AND32, SLJIT_R0, 0, SLJIT_R0, 0, SLJIT_IMM, 1);
			e.StoreByte(flags[bit], SLJIT_R0, 0);
		}
	}
	e.Commit({ 7, i.value });
	e.Jump(index);
}
}

bool DecodeFlow(Source& s, uint32_t pc, uint32_t& off, uint16_t w, Insn& i)
{
	if ((w & 0xFF00) == 0x6100)
	{
		if (!DecodeDisplacement(s, off, static_cast<uint8_t>(w), i))
			return false;
		i.emit = EmitJump;
		i.stores = true;
	}
	else if ((w & 0xFF80) == 0x4E80)
	{
		// JSR, and JMP with bit 6
		if (!DecodeEa(s, pc, off, (w >> 3) & 7, w & 7, 4, kControl, i.from))
			return false;
		i.emit = EmitJump;
		i.stores = !(w & 0x40);
	}
	else if (w == kRts || w == kRtr || w == kRtd)
	{
		uint16_t disp = 0;
		if (w == kRtd && !s.Next(off, disp))
			return false;
		i.value = w == kRtr ? 6 : 4 + static_cast<int16_t>(disp);
		i.writes = w == kRtr ? kAll : 0;
		i.emit = EmitReturn;
	}
	else
		return false;
	i.weight = 2;
	// the two words at the target are read
	i.loads = true;
	i.ends = true;
	return true;
}
}
