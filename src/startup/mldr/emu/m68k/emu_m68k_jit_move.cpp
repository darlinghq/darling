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

// MOVE, MOVEA, MOVEQ, LEA, PEA, CLR and TST

#include "emu_m68k_jit_emit.h"

namespace m68k_jit
{
namespace
{
// N and Z of the moved value, V and C clear
void Flags(Emitter& e, const Insn& i)
{
	if (i.from.mode != Mode::Imm)
		return e.TestFlags(SLJIT_S3, i.size, i.writes);
	const int32_t top = static_cast<int32_t>(static_cast<uint32_t>(i.from.disp) << (32 - 8 * i.size));
	if (i.writes & kN)
		e.StoreByte(SR(n), SLJIT_IMM, top < 0);
	if (i.writes & kZ)
		e.StoreByte(SR(z), SLJIT_IMM, top == 0);
	e.ClearVC(i.writes);
}

// Nothing of the guest changes until the last access is done. `value` of the Insn says that the source is the address
// of `from` and not what is there.
void EmitMove(Emitter& e, const Insn& i, uint32_t index)
{
	if (i.loads || i.stores)
		e.Mark(i, index);
	Pending source { -1, 0 };
	switch (i.from.mode)
	{
		case Mode::Dn: e.Move(SLJIT_MOV32, SLJIT_S3, 0, REG(D(i.from.reg))); break;
		case Mode::An: e.Move(SLJIT_MOV32, SLJIT_S3, 0, REG(A(i.from.reg))); break;
		case Mode::Imm: e.Constant(SLJIT_S3, static_cast<uint32_t>(i.from.disp)); break;
		default:
			e.Address(i.from, i.size, source);
			if (i.value)
				e.Move(SLJIT_MOV32, SLJIT_S3, 0, SLJIT_S2, 0);
			else
				e.Access(i.size, false);
			source = Emitter::Advance(i.from, i.size);
	}
	if (i.stores)
	{
		e.Address(i.to, i.size, source);
		e.Access(i.size, true);
	}
	e.Commit(source);
	e.Commit(Emitter::Advance(i.to, i.size));
	const sljit_s32 mov = i.size == 1 ? SLJIT_MOV_U8 : i.size == 2 ? SLJIT_MOV_U16 : SLJIT_MOV32;
	if (i.to.mode == Mode::Dn)
		e.Move(mov, REG(D(i.to.reg)), SLJIT_S3, 0);
	else if (i.to.mode == Mode::An)
	{
		if (i.size == 2)
			e.Move(SLJIT_MOV32_S16, SLJIT_S3, 0, SLJIT_S3, 0);
		e.Move(SLJIT_MOV32, REG(A(i.to.reg)), SLJIT_S3, 0);
	}
	Flags(e, i);
	if (i.stores)
		e.CheckStore(i, index, i.size);
}

bool DecodeForm(Source& s, uint32_t pc, uint32_t& off, uint16_t w, Insn& i)
{
	const unsigned mode = (w >> 3) & 7;
	const unsigned reg = w & 7;
	const unsigned other = (w >> 9) & 7;
	i.writes = kNZVC;
	if ((w & 0xF100) == 0x7000)
	{
		i.size = 4;
		i.from = { Mode::Imm, 0, -1, false, 0, static_cast<int8_t>(w) };
		i.to = { Mode::Dn, static_cast<int8_t>(other), -1, false, 0, 0 };
		return true;
	}
	if (w >> 14 == 0 && w >> 12)
	{
		i.size = (w >> 12) == 1 ? 1 : (w >> 12) == 3 ? 2 : 4;
		const unsigned to = (w >> 6) & 7;
		// no byte of an address register
		const unsigned any = i.size == 1 ? kAll12 & ~Bit(1, 0) : kAll12;
		if (!DecodeEa(s, pc, off, mode, reg, i.size, any, i.from))
			return false;
		if (to != 1)
			return DecodeEa(s, pc, off, to, other, i.size, kDataAlterable, i.to);
		i.writes = 0;
		i.to = { Mode::An, static_cast<int8_t>(other), -1, false, 0, 0 };
		return i.size != 1;
	}
	i.size = 4;
	if ((w & 0xF1C0) == 0x41C0 || (w & 0xFFC0) == 0x4840)
	{
		const bool lea = (w & 0x0100) != 0;
		i.writes = 0;
		i.value = 1;
		i.to = { lea ? Mode::An : Mode::PreDec, static_cast<int8_t>(lea ? other : 7), -1, false, 0, 0 };
		return DecodeEa(s, pc, off, mode, reg, 4, kControl, i.from);
	}
	const unsigned bits = (w >> 6) & 3;
	if (bits == 3)
		return false;
	i.size = static_cast<uint8_t>(1u << bits);
	if ((w & 0xFF00) == 0x4200)
	{
		i.from = { Mode::Imm, 0, -1, false, 0, 0 };
		return DecodeEa(s, pc, off, mode, reg, i.size, kDataAlterable, i.to);
	}
	if ((w & 0xFF00) == 0x4A00)
		return DecodeEa(s, pc, off, mode, reg, i.size, i.size == 1 ? kAll12 & ~Bit(1, 0) : kAll12, i.from);
	return false;
}

}

bool DecodeMove(Source& s, uint32_t pc, uint32_t& off, uint16_t w, Insn& i)
{
	if (!DecodeForm(s, pc, off, w, i))
		return false;
	i.emit = EmitMove;
	i.loads = !i.value && InMemory(i.from);
	i.stores = InMemory(i.to);
	return true;
}
}
