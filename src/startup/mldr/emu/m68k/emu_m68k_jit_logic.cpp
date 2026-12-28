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

// AND, OR, EOR, NOT, ANDI, ORI and EORI

#include "emu_m68k_jit_emit.h"

namespace m68k_jit
{
namespace
{
// S3 = the operand. The address register of a memory operand is the caller's to commit.
void Fetch(Emitter& e, const Insn& i, uint32_t index, const Ea& ea)
{
	if (ea.mode == Mode::Dn)
		e.Move(SLJIT_MOV32, SLJIT_S3, 0, REG(D(ea.reg)));
	else if (ea.mode == Mode::Imm)
		e.Constant(SLJIT_S3, static_cast<uint32_t>(ea.disp));
	else
	{
		e.Mark(i, index);
		e.Address(ea, i.size, { -1, 0 });
		if (i.stores)
			e.OnePage(i, index, i.size);
		e.Access(i.size, false);
	}
}

// `op` of the Insn is the host's operation. It is commutative, so S3 takes the operand that can be in memory.
void EmitLogic(Emitter& e, const Insn& i, uint32_t index)
{
	const bool to_memory = InMemory(i.to);
	const Ea& first = to_memory ? i.to : i.from;
	const Ea& second = to_memory ? i.from : i.to;
	Fetch(e, i, index, first);
	if (second.mode == Mode::Imm)
		sljit_emit_op2(e.c, i.op, SLJIT_S3, 0, SLJIT_S3, 0, SLJIT_IMM, second.disp);
	else
		sljit_emit_op2(e.c, i.op, SLJIT_S3, 0, SLJIT_S3, 0, REG(D(second.reg)));
	if (to_memory)
		e.Access(i.size, true);
	e.Commit(Emitter::Advance(first, i.size));
	if (!to_memory)
		e.Move(i.size == 1 ? SLJIT_MOV_U8 : i.size == 2 ? SLJIT_MOV_U16 : SLJIT_MOV32, REG(D(i.to.reg)), SLJIT_S3, 0);
	e.TestFlags(SLJIT_S3, i.size, i.writes);
	if (to_memory)
		e.CheckStore(i, index, i.size);
}

// every mode but An
constexpr unsigned kData = kAll12 & ~Bit(1, 0);

bool DecodeForm(Source& s, uint32_t pc, uint32_t& off, uint16_t w, Insn& i)
{
	const unsigned line = w >> 12;
	const unsigned mode = (w >> 3) & 7;
	const unsigned reg = w & 7;
	const unsigned bits = (w >> 6) & 3;
	const Ea dn { Mode::Dn, static_cast<int8_t>((w >> 9) & 7), -1, false, 0, 0 };
	i.emit = EmitLogic;
	i.size = static_cast<uint8_t>(1u << bits);
	i.writes = kNZVC;
	if (line == 0x8 || line == 0xB || line == 0xC)
	{
		// size 3 is DIVx, CMPA and MULx
		if (bits == 3)
			return false;
		i.op = line == 0x8 ? SLJIT_OR32 : line == 0xB ? SLJIT_XOR32 : SLJIT_AND32;
		if (w & 0x0100)
		{
			// with a register as the destination these are SBCD, PACK, UNPK, CMPM, ABCD and EXG, but EOR Dn,Dn
			i.from = dn;
			return DecodeEa(s, pc, off, mode, reg, i.size, line == 0xB ? kDataAlterable : kMemoryAlterable, i.to);
		}
		i.to = dn;
		return line != 0xB && DecodeEa(s, pc, off, mode, reg, i.size, kData, i.from);
	}
	const unsigned group = w & 0xFF00;
	if (group == 0x0000 || group == 0x0200 || group == 0x0A00)
	{
		// the immediate comes before the destination's extension words
		if (bits == 3 || !DecodeEa(s, pc, off, 7, 4, i.size, kAll12, i.from))
			return false;
		i.op = group == 0x0000 ? SLJIT_OR32 : group == 0x0200 ? SLJIT_AND32 : SLJIT_XOR32;
		return DecodeEa(s, pc, off, mode, reg, i.size, kDataAlterable, i.to);
	}
	if (group == 0x4600 && bits != 3)
	{
		// EOR with all ones
		i.op = SLJIT_XOR32;
		i.from = { Mode::Imm, 0, -1, false, 0, -1 };
		return DecodeEa(s, pc, off, mode, reg, i.size, kDataAlterable, i.to);
	}
	return false;
}
}

bool DecodeLogic(Source& s, uint32_t pc, uint32_t& off, uint16_t w, Insn& i)
{
	if (!DecodeForm(s, pc, off, w, i))
		return false;
	i.stores = InMemory(i.to);
	i.loads = InMemory(i.from) || i.stores;
	return true;
}
}
