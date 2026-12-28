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

// AND, OR, EOR, NOT, ANDI, ORI, EORI, the last three also to CCR, and MOVE to and from CCR

#include "emu_m68k_jit_emit.h"

namespace m68k_jit
{
namespace
{
// the flags in the order of their bits in the CCR
constexpr struct
{
	uint8_t flag;
	sljit_sw off;
} kCcr[] = { { kC, SR(c) }, { kV, SR(v) }, { kZ, SR(z) }, { kN, SR(n) }, { kX, SR(x) } };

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

// ANDI, ORI and EORI to CCR: `value` is the immediate
void EmitCcrImmediate(Emitter& e, const Insn& i, uint32_t)
{
	for (unsigned bit = 0; bit < 5; bit++)
	{
		if (!(i.writes & kCcr[bit].flag))
			continue;
		e.Move(SLJIT_MOV32_U8, SLJIT_R0, 0, REG(kCcr[bit].off));
		sljit_emit_op2(e.c, i.op, SLJIT_R0, 0, SLJIT_R0, 0, SLJIT_IMM, (i.value >> bit) & 1);
		e.StoreByte(kCcr[bit].off, SLJIT_R0, 0);
	}
}

void EmitToCcr(Emitter& e, const Insn& i, uint32_t index)
{
	Fetch(e, i, index, i.from);
	e.Commit(Emitter::Advance(i.from, i.size));
	for (unsigned bit = 0; bit < 5; bit++)
	{
		if (!(i.writes & kCcr[bit].flag))
			continue;
		sljit_emit_op2(e.c, SLJIT_LSHR32, SLJIT_R0, 0, SLJIT_S3, 0, SLJIT_IMM, bit);
		sljit_emit_op2(e.c, SLJIT_AND32, SLJIT_R0, 0, SLJIT_R0, 0, SLJIT_IMM, 1);
		e.StoreByte(kCcr[bit].off, SLJIT_R0, 0);
	}
}

void EmitFromCcr(Emitter& e, const Insn& i, uint32_t index)
{
	e.Constant(SLJIT_S3, 0);
	for (unsigned bit = 0; bit < 5; bit++)
	{
		e.Move(SLJIT_MOV32_U8, SLJIT_R0, 0, REG(kCcr[bit].off));
		sljit_emit_op2(e.c, SLJIT_SHL32, SLJIT_R0, 0, SLJIT_R0, 0, SLJIT_IMM, bit);
		sljit_emit_op2(e.c, SLJIT_OR32, SLJIT_S3, 0, SLJIT_S3, 0, SLJIT_R0, 0);
	}
	if (i.to.mode == Mode::Dn)
		return e.Move(SLJIT_MOV_U16, REG(D(i.to.reg)), SLJIT_S3, 0);
	e.Mark(i, index);
	e.Address(i.to, i.size, { -1, 0 });
	e.Access(i.size, true);
	e.Commit(Emitter::Advance(i.to, i.size));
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
		if (mode != 7 || reg != 4)
			return DecodeEa(s, pc, off, mode, reg, i.size, kDataAlterable, i.to);
		// the word form is to SR, which is privileged
		i.emit = EmitCcrImmediate;
		i.value = i.from.disp;
		i.writes = i.reads = kAll;
		return i.size == 1;
	}
	if (group == 0x4600 && bits != 3)
	{
		// EOR with all ones
		i.op = SLJIT_XOR32;
		i.from = { Mode::Imm, 0, -1, false, 0, -1 };
		return DecodeEa(s, pc, off, mode, reg, i.size, kDataAlterable, i.to);
	}
	i.size = 2;
	if ((w & 0xFFC0) == 0x44C0)
	{
		i.emit = EmitToCcr;
		i.writes = kAll;
		return DecodeEa(s, pc, off, mode, reg, 2, kData, i.from);
	}
	if ((w & 0xFFC0) != 0x42C0)
		return false;
	i.emit = EmitFromCcr;
	i.writes = 0;
	i.reads = kAll;
	return DecodeEa(s, pc, off, mode, reg, 2, kDataAlterable, i.to);
}
}

bool DecodeLogic(Source& s, uint32_t pc, uint32_t& off, uint16_t w, Insn& i)
{
	if (!DecodeForm(s, pc, off, w, i))
		return false;
	i.stores = InMemory(i.to);
	i.loads = InMemory(i.from) || (i.emit == EmitLogic && i.stores);
	return true;
}
}
