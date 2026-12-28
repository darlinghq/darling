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

// Translation of a block: the decoding of the compiled set, what its families share, and the code that SLJIT emits for
// the block. The semantics are those of Moira's handlers (MoiraExec_cpp.h, MoiraALU_cpp.h), against which
// tests/mldr/m68k_jit_diff.c compares them.

#include "emu_m68k_jit_emit.h"

namespace m68k_jit
{
// one line for each family, emu_m68k_jit_<family>.cpp
#define FAMILIES(F) \
	F(Arith) \
	F(Bitfield) \
	F(Bits) \
	F(Branch) \
	F(Extended) \
	F(Flow) \
	F(Logic) \
	F(Move) \
	F(Muldiv) \
	F(Multi) \
	F(Shift) \
	F(Sr)

#define DECLARE(name) bool Decode##name(Source& s, uint32_t pc, uint32_t& off, uint16_t w, Insn& i);
FAMILIES(DECLARE)
#undef DECLARE

bool DecodeEa(Source& s, uint32_t pc, uint32_t& off, unsigned mode, unsigned reg, unsigned size, unsigned allowed, Ea& ea)
{
	if (mode == 7 && reg > 4)
		return false;
	if (!(allowed & Bit(mode, reg)))
		return false;
	ea = { Mode::Mem, static_cast<int8_t>(reg), -1, false, 0, 0 };
	// where a pc-relative displacement counts from
	const uint32_t here = pc + off;
	uint16_t w = 0;
	uint16_t low = 0;
	switch (mode < 7 ? mode : 7 + reg)
	{
		case 0: ea.mode = Mode::Dn; return true;
		case 1: ea.mode = Mode::An; return true;
		case 2: return true;
		case 3: ea.mode = Mode::PostInc; return true;
		case 4: ea.mode = Mode::PreDec; return true;
		case 5:
			if (!s.Next(off, w))
				return false;
			ea.disp = static_cast<int16_t>(w);
			return true;
		case 7:
		case 8:
		case 9:
			if (!s.Next(off, w) || (reg == 1 && !s.Next(off, low)))
				return false;
			ea.reg = -1;
			ea.disp = static_cast<int32_t>(reg == 1 ? static_cast<uint32_t>(w) << 16 | low
				: (reg == 2 ? here : 0) + static_cast<uint32_t>(static_cast<int16_t>(w)));
			return true;
		case 6:
		case 10:
			// the brief format only
			if (!s.Next(off, w) || (w & 0x100))
				return false;
			ea.index = static_cast<int8_t>(w >> 12);
			ea.wide = w & 0x800;
			ea.scale = (w >> 9) & 3;
			ea.disp = static_cast<int8_t>(w);
			if (mode == 7)
			{
				ea.reg = -1;
				ea.disp = static_cast<int32_t>(here + static_cast<uint32_t>(ea.disp));
			}
			return true;
		default:
			if (!s.Next(off, w) || (size == 4 && !s.Next(off, low)))
				return false;
			ea.mode = Mode::Imm;
			ea.disp = static_cast<int32_t>(size == 4 ? static_cast<uint32_t>(w) << 16 | low : w);
			return true;
	}
}

// Each pair of conditions is one value, zero where the even one holds.
sljit_jump* Emitter::UnlessCondition(unsigned cc)
{
	static const sljit_sw first[8] = { 0, SR(c), SR(c), SR(z), SR(v), SR(n), SR(n), SR(n) };
	const unsigned pair = cc >> 1;
	Move(SLJIT_MOV_U8, SLJIT_R0, 0, REG(first[pair]));
	if (pair >= 6)
	{
		Move(SLJIT_MOV_U8, SLJIT_R1, 0, REG(SR(v)));
		sljit_emit_op2(c, SLJIT_XOR, SLJIT_R0, 0, SLJIT_R0, 0, SLJIT_R1, 0);
	}
	if (pair == 1 || pair == 7)
	{
		Move(SLJIT_MOV_U8, SLJIT_R1, 0, REG(SR(z)));
		sljit_emit_op2(c, SLJIT_OR, SLJIT_R0, 0, SLJIT_R0, 0, SLJIT_R1, 0);
	}
	return sljit_emit_cmp(c, cc & 1 ? SLJIT_EQUAL : SLJIT_NOT_EQUAL, SLJIT_R0, 0, SLJIT_IMM, 0);
}

void Emitter::TestFlags(sljit_s32 src, unsigned size, uint8_t need)
{
	if (need & (kN | kZ))
	{
		sljit_emit_op2(c, SLJIT_SHL32, SLJIT_R2, 0, src, 0, SLJIT_IMM, 32 - 8 * size);
		if (need & kZ)
		{
			sljit_emit_op2u(c, SLJIT_SUB32 | SLJIT_SET_Z, SLJIT_R2, 0, SLJIT_IMM, 0);
			StoreCondition(SLJIT_EQUAL, need, kZ, SR(z));
		}
		StoreSign(need);
	}
	ClearVC(need);
}

namespace
{
constexpr DecodeFn kFamilies[] = {
#define DECODER(name) Decode##name,
	FAMILIES(DECODER)
#undef DECODER
};

// The instruction at `off`, which moves past it; false for one that is not compiled or cannot be read
bool Decode(Source& s, uint32_t pc, uint32_t& off, Insn& i)
{
	uint32_t next = off;
	uint16_t w;
	if (!s.Next(next, w))
		return false;
	for (const DecodeFn family : kFamilies)
	{
		uint32_t end = next;
		i = {};
		i.off = static_cast<uint16_t>(off);
		i.opcode = w;
		if (family(s, pc, end, w, i))
		{
			off = end;
			i.next = static_cast<uint16_t>(off);
			return true;
		}
	}
	return false;
}
}

size_t Translate(Block& b, uint32_t mask, const uint8_t* lowmem, void* pool, void* buffer, size_t size)
{
	Source source { b.source, b.pc & mask, mask, 0 };
	Insn insns[kMaxInsns];
	uint32_t n = 0;
	uint32_t off = 0;
	uint32_t weight = 0;
	while (n < kMaxInsns)
	{
		uint32_t next = off;
		Insn& i = insns[n];
		if (!Decode(source, b.pc, next, i) || !source.Read(next + 4))
			break;
		weight += i.weight ? i.weight : 1;
		if (weight > kMaxInsns)
			break;
		n++;
		off = next;
		if (i.ends)
			break;
	}
	b.code = nullptr;
	b.ninsns = n;
	b.nbytes = n ? off + 4 : source.have ? 2 : 0;
	if (!n)
		return 0;

	// A flag that is written again before anything reads it need not be written. What reads all of them: a store,
	// which can leave the block, and a fault, which reports the SR from before the instruction.
	uint8_t live = kAll;
	for (uint32_t k = n; k-- > 0;)
	{
		Insn& i = insns[k];
		if (i.stores)
			live = kAll;
		const uint8_t writes = i.writes;
		i.writes &= live;
		live = static_cast<uint8_t>((live & ~writes) | i.reads);
		if (i.loads || i.stores)
			live = kAll;
	}

	sljit_compiler* const c = sljit_create_compiler(pool);
	if (!c)
		return 0;
	sljit_emit_enter(c, 0, SLJIT_ARGS2V(P, P), 4, 6, 0);
	Emitter e { c, b.pc, mask, lowmem, n, b.nbytes, sljit_emit_label(c) };
	for (uint32_t k = 0; k < n; k++)
		insns[k].emit(e, insns[k], k);
	// the end of the block, unless its last instruction never reaches it
	if (!insns[n - 1].ends)
	{
		e.Spend(n);
		e.Leave(b.pc + off);
	}

	sljit_generate_code_buffer out { buffer, size, 0 };
	b.code = reinterpret_cast<Code>(sljit_generate_code(c, SLJIT_GENERATE_CODE_BUFFER, &out));
	const size_t used = b.code ? sljit_get_generated_code_size(c) : 0;
	sljit_free_compiler(c);
	return used;
}
}
