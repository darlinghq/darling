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
	F(Branch) \
	F(Move)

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
		e.CheckStore(i, index);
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

namespace
{
// SLJIT gives Z and one other condition per operation, so C and V each take one more
void EmitAlu(Emitter& e, const Insn& i, uint32_t)
{
	sljit_compiler* const c = e.c;
	e.Move(SLJIT_MOV32, SLJIT_R0, 0, REG(D(i.to.reg)));
	if (i.from.mode == Mode::Imm)
		e.Move(SLJIT_MOV32, SLJIT_R1, 0, SLJIT_IMM, i.from.disp);
	else
		e.Move(SLJIT_MOV32, SLJIT_R1, 0, REG(D(i.from.reg)));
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
	if (i.value)
		e.Move(SLJIT_MOV32, REG(D(i.to.reg)), SLJIT_R2, 0);
}
}

// `op` of the Insn is SLJIT_ADD32 or SLJIT_SUB32, and `value` whether the result is kept
bool DecodeArith(Source&, uint32_t, uint32_t&, uint16_t w, Insn& i)
{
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

namespace
{
void EmitBcc(Emitter& e, const Insn& i, uint32_t index)
{
	const unsigned cc = (i.opcode >> 8) & 15;
	sljit_compiler* const c = e.c;
	sljit_jump* const not_taken = cc ? e.UnlessCondition(cc) : nullptr;
	e.Take(i, index, [] {});
	if (not_taken)
		sljit_set_label(not_taken, sljit_emit_label(c));
}

void EmitDbcc(Emitter& e, const Insn& i, uint32_t index)
{
	const unsigned cc = (i.opcode >> 8) & 15;
	const unsigned dn = i.opcode & 7;
	// DBT never branches
	if (cc == 0)
		return;
	sljit_compiler* const c = e.c;
	sljit_jump* const holds = cc > 1 ? e.UnlessCondition(cc ^ 1) : nullptr;
	e.Move(SLJIT_MOV_U16, SLJIT_R0, 0, REG(D(dn)));
	sljit_jump* const expired = sljit_emit_cmp(c, SLJIT_EQUAL, SLJIT_R0, 0, SLJIT_IMM, 0);
	e.Take(i, index, [&] {
		sljit_emit_op2(c, SLJIT_SUB, SLJIT_R0, 0, SLJIT_R0, 0, SLJIT_IMM, 1);
		e.Move(SLJIT_MOV_U16, REG(D(dn)), SLJIT_R0, 0);
	});
	sljit_set_label(expired, sljit_emit_label(c));
	e.Move(SLJIT_MOV_U16, REG(D(dn)), SLJIT_IMM, 0xFFFF);
	if (holds)
		sljit_set_label(holds, sljit_emit_label(c));
}
}

// `value` of the Insn is the target's offset from the block's start
bool DecodeBranch(Source& s, uint32_t, uint32_t& off, uint16_t w, Insn& i)
{
	const unsigned cc = (w >> 8) & 15;
	const bool dbcc = (w & 0xF0F8) == 0x50C8;
	// without BSR and the 32-bit displacement
	if (!dbcc && ((w & 0xF000) != 0x6000 || cc == 1 || (w & 0xFF) == 0xFF))
		return false;
	int32_t disp = static_cast<int8_t>(w);
	if (dbcc || !(w & 0xFF))
	{
		uint16_t ext;
		if (!s.Next(off, ext))
			return false;
		disp = static_cast<int16_t>(ext);
	}
	i.value = i.off + 2 + disp;
	// a branch to an odd address is left to the interpreter
	if (i.value & 1)
		return false;
	i.emit = dbcc ? EmitDbcc : EmitBcc;
	// taken, it leaves the block
	i.reads = kAll;
	i.ends = !dbcc && cc == 0;
	return true;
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
	while (n < kMaxInsns)
	{
		uint32_t next = off;
		Insn& i = insns[n];
		if (!Decode(source, b.pc, next, i) || !source.Read(next + 4))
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
	sljit_emit_enter(c, 0, SLJIT_ARGS2V(P, P), 4, 4, 0);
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
