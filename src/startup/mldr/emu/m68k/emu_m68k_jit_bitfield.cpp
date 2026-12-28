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

// BFTST, BFEXTU, BFEXTS, BFFFO, BFCHG, BFCLR, BFSET and BFINS on Dn and memory

#include "emu_m68k_jit_emit.h"

namespace m68k_jit
{
namespace
{
// bits 8 to 10 of the opcode
enum : unsigned { kTst, kExtu, kChg, kExts, kClr, kFfo, kSet, kIns };

// `value` of the Insn is the extension word, `op` the kind
constexpr bool Changes(unsigned kind)
{
	return kind == kChg || kind == kClr || kind == kSet || kind == kIns;
}

void Op(Emitter& e, sljit_s32 op, sljit_s32 dst, sljit_s32 a, sljit_s32 b)
{
	sljit_emit_op2(e.c, op, dst, 0, a, 0, b, 0);
}

void OpImm(Emitter& e, sljit_s32 op, sljit_s32 dst, sljit_s32 a, sljit_sw b)
{
	sljit_emit_op2(e.c, op, dst, 0, a, 0, SLJIT_IMM, b);
}

// The offset as the instruction gives it, all 32 bits of it
void Offset(Emitter& e, const Insn& i, sljit_s32 reg)
{
	if (i.value & 0x800)
		e.Move(SLJIT_MOV32, reg, 0, REG(D((i.value >> 6) & 7)));
	else
		e.Constant(reg, (i.value >> 6) & 31);
}

// The width less one, 0 to 31: a width of 0 means 32
void Width(Emitter& e, const Insn& i, sljit_s32 reg)
{
	if (!(i.value & 0x20))
		return e.Constant(reg, (i.value - 1) & 31);
	e.Move(SLJIT_MOV32, reg, 0, REG(D(i.value & 7)));
	e.Add(reg, -1);
	OpImm(e, SLJIT_AND32, reg, reg, 31);
}

// As many set bits as the field is wide, from bit 31 down; `wm1` receives the width less one
void Top(Emitter& e, const Insn& i, sljit_s32 reg, sljit_s32 wm1)
{
	Width(e, i, wm1);
	sljit_emit_op2(e.c, SLJIT_ASHR32, reg, 0, SLJIT_IMM, INT32_MIN, wm1, 0);
}

// The inserted value with the field at bit 31; clobbers R3
void Inserted(Emitter& e, const Insn& i, sljit_s32 reg)
{
	Width(e, i, SLJIT_R3);
	OpImm(e, SLJIT_XOR32, SLJIT_R3, SLJIT_R3, 31);
	e.Move(SLJIT_MOV32, reg, 0, REG(D((i.value >> 12) & 7)));
	Op(e, SLJIT_SHL32, reg, reg, SLJIT_R3);
}

// What BFCHG, BFCLR, BFSET and BFINS do to S3, where `mask` has the field's bits in it; BFINS then needs the new bits.
// Clobbers `mask`.
void Change(Emitter& e, unsigned kind, sljit_s32 mask)
{
	if (kind == kChg)
		return Op(e, SLJIT_XOR32, SLJIT_S3, SLJIT_S3, mask);
	if (kind == kSet)
		return Op(e, SLJIT_OR32, SLJIT_S3, SLJIT_S3, mask);
	OpImm(e, SLJIT_XOR32, mask, mask, -1);
	Op(e, SLJIT_AND32, SLJIT_S3, SLJIT_S3, mask);
}

// BFEXTU, BFEXTS and BFFFO into their Dn, from the field at the top of S5, the rest of which is clear
void Result(Emitter& e, const Insn& i)
{
	sljit_compiler* const c = e.c;
	const sljit_sw dn = D((i.value >> 12) & 7);
	Width(e, i, SLJIT_R1);
	if (i.op == kFfo)
	{
		// the first set bit of the field, or its width
		sljit_emit_op1(c, SLJIT_CLZ32, SLJIT_R2, 0, SLJIT_S5, 0);
		sljit_jump* const found = sljit_emit_cmp(c, SLJIT_NOT_EQUAL | SLJIT_32, SLJIT_S5, 0, SLJIT_IMM, 0);
		OpImm(e, SLJIT_ADD32, SLJIT_R2, SLJIT_R1, 1);
		sljit_set_label(found, sljit_emit_label(c));
		Offset(e, i, SLJIT_R3);
		Op(e, SLJIT_ADD32, SLJIT_R2, SLJIT_R2, SLJIT_R3);
	}
	else
	{
		OpImm(e, SLJIT_XOR32, SLJIT_R1, SLJIT_R1, 31);
		Op(e, i.op == kExts ? SLJIT_ASHR32 : SLJIT_LSHR32, SLJIT_R2, SLJIT_S5, SLJIT_R1);
	}
	e.Move(SLJIT_MOV32, REG(dn), SLJIT_R2, 0);
}

// On a data register the offset counts modulo 32, and the field wraps around
void EmitRegister(Emitter& e, const Insn& i, uint32_t)
{
	const sljit_sw dy = D(i.opcode & 7);
	e.Move(SLJIT_MOV32, SLJIT_S3, 0, REG(dy));
	Offset(e, i, SLJIT_R0);
	Top(e, i, SLJIT_R2, SLJIT_R1);
	// S5 is the field at the top, whose N and Z are the flags
	if (i.op == kIns)
		Inserted(e, i, SLJIT_S5);
	else
	{
		Op(e, SLJIT_ROTL32, SLJIT_S5, SLJIT_S3, SLJIT_R0);
		Op(e, SLJIT_AND32, SLJIT_S5, SLJIT_S5, SLJIT_R2);
	}
	if (Changes(i.op))
	{
		Op(e, SLJIT_ROTR32, SLJIT_R2, SLJIT_R2, SLJIT_R0);
		Change(e, i.op, SLJIT_R2);
		if (i.op == kIns)
		{
			Op(e, SLJIT_ROTR32, SLJIT_R2, SLJIT_S5, SLJIT_R0);
			Op(e, SLJIT_OR32, SLJIT_S3, SLJIT_S3, SLJIT_R2);
		}
		e.Move(SLJIT_MOV32, REG(dy), SLJIT_S3, 0);
	}
	else if (i.op != kTst)
		Result(e, i);
	e.TestFlags(SLJIT_S5, 4, i.writes);
}

// S2 = the address S4 + `add`
void At(Emitter& e, int32_t add)
{
	e.Move(SLJIT_MOV32, SLJIT_S2, 0, SLJIT_S4, 0);
	e.Add(SLJIT_S2, add);
}

// The offset within the first byte, 0 to 7
void BitOffset(Emitter& e, const Insn& i, sljit_s32 reg)
{
	Offset(e, i, reg);
	OpImm(e, SLJIT_AND32, reg, reg, 7);
}

// A jump that is taken when the field does not reach the fifth byte
sljit_jump* UnlessSpills(Emitter& e, const Insn& i)
{
	BitOffset(e, i, SLJIT_R0);
	Width(e, i, SLJIT_R1);
	Op(e, SLJIT_ADD32, SLJIT_R0, SLJIT_R0, SLJIT_R1);
	return sljit_emit_cmp(e.c, SLJIT_LESS | SLJIT_32, SLJIT_R0, 0, SLJIT_IMM, 32);
}

// S5, which has the first four bytes, becomes the field and what follows it from bit 31 on; `fifth` is in S3
void Align(Emitter& e, const Insn& i, bool fifth)
{
	BitOffset(e, i, SLJIT_R0);
	Op(e, SLJIT_SHL32, SLJIT_S5, SLJIT_S5, SLJIT_R0);
	if (!fifth)
		return;
	Op(e, SLJIT_SHL32, SLJIT_R3, SLJIT_S3, SLJIT_R0);
	OpImm(e, SLJIT_LSHR32, SLJIT_R3, SLJIT_R3, 8);
	Op(e, SLJIT_OR32, SLJIT_S5, SLJIT_S5, SLJIT_R3);
}

// Moira reads the long at the field's first byte, whatever the width, and writes it back if the instruction changes the
// field; then the same with the byte after the long, if the field reaches it
void EmitMemory(Emitter& e, const Insn& i, uint32_t index)
{
	sljit_compiler* const c = e.c;
	const bool changes = Changes(i.op);
	e.Mark(i, index);
	e.Address(i.to, 4, { -1, 0 });
	// the offset's whole bytes, rounded down
	Offset(e, i, SLJIT_R0);
	OpImm(e, SLJIT_ASHR32, SLJIT_R0, SLJIT_R0, 3);
	Op(e, SLJIT_ADD32, SLJIT_S4, SLJIT_S2, SLJIT_R0);
	if (changes)
	{
		At(e, 0);
		e.OnePage(i, index, 5);
	}
	At(e, 0);
	e.Access(4, false);
	e.Move(SLJIT_MOV32, SLJIT_S5, 0, SLJIT_S3, 0);
	if (changes)
	{
		BitOffset(e, i, SLJIT_R0);
		Top(e, i, SLJIT_R2, SLJIT_R1);
		Op(e, SLJIT_LSHR32, SLJIT_R2, SLJIT_R2, SLJIT_R0);
		Change(e, i.op, SLJIT_R2);
		if (i.op == kIns)
		{
			Inserted(e, i, SLJIT_R2);
			Op(e, SLJIT_LSHR32, SLJIT_R2, SLJIT_R2, SLJIT_R0);
			Op(e, SLJIT_OR32, SLJIT_S3, SLJIT_S3, SLJIT_R2);
		}
		e.Access(4, true, true);
	}
	sljit_jump* const inside = UnlessSpills(e, i);
	At(e, 4);
	e.Access(1, false);
	Align(e, i, true);
	if (changes)
	{
		// the field's end is at the top of the byte, 8 - bit offset above where it would be in the long
		BitOffset(e, i, SLJIT_R0);
		sljit_emit_op2(c, SLJIT_SUB32, SLJIT_R0, 0, SLJIT_IMM, 8, SLJIT_R0, 0);
		Top(e, i, SLJIT_R2, SLJIT_R1);
		Op(e, SLJIT_SHL32, SLJIT_R2, SLJIT_R2, SLJIT_R0);
		Change(e, i.op, SLJIT_R2);
		if (i.op == kIns)
		{
			Inserted(e, i, SLJIT_R2);
			Op(e, SLJIT_SHL32, SLJIT_R2, SLJIT_R2, SLJIT_R0);
			Op(e, SLJIT_OR32, SLJIT_S3, SLJIT_S3, SLJIT_R2);
		}
		// CheckStore then looks from the fifth byte on: it can miss the long only in the source's last 4 bytes, which
		// follow the last instruction and are fetched again
		e.Access(1, true, true);
	}
	sljit_jump* const done = sljit_emit_jump(c, SLJIT_JUMP);
	sljit_set_label(inside, sljit_emit_label(c));
	Align(e, i, false);
	sljit_set_label(done, sljit_emit_label(c));

	// S5 = the field at the top, whose N and Z are the flags; for BFINS those of the inserted value
	if (i.op == kIns)
		Inserted(e, i, SLJIT_S5);
	else
	{
		Top(e, i, SLJIT_R2, SLJIT_R1);
		Op(e, SLJIT_AND32, SLJIT_S5, SLJIT_S5, SLJIT_R2);
	}
	e.TestFlags(SLJIT_S5, 4, i.writes);
	if (changes)
		e.CheckStore(i, index, 4);
	else if (i.op != kTst)
		Result(e, i);
}
}

bool DecodeBitfield(Source& s, uint32_t pc, uint32_t& off, uint16_t w, Insn& i)
{
	if ((w & 0xF8C0) != 0xE8C0)
		return false;
	const unsigned kind = (w >> 8) & 7;
	const unsigned mode = (w >> 3) & 7;
	uint16_t ext;
	if (!s.Next(off, ext))
		return false;
	i.op = static_cast<int32_t>(kind);
	i.value = ext;
	i.size = 4;
	i.writes = kNZVC;
	if (!mode)
	{
		i.emit = EmitRegister;
		return true;
	}
	i.emit = EmitMemory;
	i.loads = true;
	i.stores = Changes(kind);
	// under 900 bytes of host code with the stores, else under 400
	i.weight = i.stores ? 3 : 1;
	return DecodeEa(s, pc, off, mode, w & 7, 4, i.stores ? kControl & kMemoryAlterable : kControl, i.to);
}
}
