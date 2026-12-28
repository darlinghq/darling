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

// RTS

#include "emu_m68k_jit_emit.h"

namespace m68k_jit
{
namespace
{
void EmitRts(Emitter& e, const Insn& i, uint32_t index)
{
	const Ea top { Mode::PostInc, 7, -1, false, 0, 0 };
	e.Mark(i, index);
	e.Address(top, 4, { -1, 0 });
	e.Access(4, false);
	e.Move(SLJIT_MOV32, SLJIT_S4, 0, SLJIT_S3, 0);
	e.CheckTarget(i, index);
	e.Commit(Emitter::Advance(top, 4));
	e.Jump(index);
}
}

bool DecodeFlow(Source&, uint32_t, uint32_t&, uint16_t w, Insn& i)
{
	if (w != 0x4E75)
		return false;
	i.emit = EmitRts;
	i.loads = true;
	i.ends = true;
	return true;
}
}
