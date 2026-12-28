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

// Translation of a block: the decoder of the compiled set and the code that SLJIT emits for it. The semantics are those
// of Moira's handlers (MoiraExec_cpp.h, MoiraALU_cpp.h), against which tests/mldr/m68k_jit_diff.c compares them.

#include "emu_m68k_jit.h"

#include "emu_m68k.h"
#include "sljitLir.h"

namespace m68k_jit
{
namespace
{
enum : uint8_t { kX = 1, kN = 2, kZ = 4, kV = 8, kC = 16, kNZVC = kN | kZ | kV | kC, kAll = kX | kNZVC };

enum class Kind : uint8_t { Moveq, Move, Alu, Bcc, Dbcc };

struct Insn
{
	Kind kind;
	uint8_t dst;
	uint8_t src;
	// the condition of Bcc (0 is BRA) and DBcc
	uint8_t cc;
	// the flags that the instruction writes; after the liveness pass, those that have to be written
	uint8_t flags;
	// the offset from the block's start
	uint16_t off;
	// Alu: SLJIT_ADD32 or SLJIT_SUB32, with a register or an immediate source, and whether the result is kept
	int32_t op;
	bool immediate;
	bool store;
	// the immediate, or the branch target's offset from the block's start
	int32_t value;
};

uint16_t Word(const uint8_t* p)
{
	return static_cast<uint16_t>(p[0] << 8 | p[1]);
}

// The length of an instruction of the compiled set, 0 for any other
uint32_t Length(uint16_t w)
{
	if ((w & 0xF000) == 0x6000)
	{
		// without BSR and the 32-bit displacement
		if ((w & 0x0F00) == 0x0100 || (w & 0xFF) == 0xFF)
			return 0;
		return w & 0xFF ? 2 : 4;
	}
	if ((w & 0xF0F8) == 0x50C8)
		return 4;
	// MOVEQ; MOVE.L, ADD.L, SUB.L, CMP.L Dn,Dn; ADDQ.L, SUBQ.L #,Dn
	if ((w & 0xF100) == 0x7000 || (w & 0xF1F8) == 0x2000 || (w & 0xF1F8) == 0xD080 || (w & 0xF1F8) == 0x9080
		|| (w & 0xF1F8) == 0xB080 || (w & 0xF0F8) == 0x5080)
		return 2;
	return 0;
}

Insn Decode(const uint8_t* source, uint32_t off)
{
	const uint16_t w = Word(source + off);
	Insn i {};
	i.off = static_cast<uint16_t>(off);
	i.dst = (w >> 9) & 7;
	i.src = w & 7;
	i.cc = (w >> 8) & 15;
	const bool dbcc = (w & 0xF0F8) == 0x50C8;
	if (dbcc || (w & 0xF000) == 0x6000)
	{
		i.kind = dbcc ? Kind::Dbcc : Kind::Bcc;
		if (dbcc)
			i.dst = w & 7;
		const int32_t disp = !dbcc && (w & 0xFF) ? static_cast<int8_t>(w)
			: static_cast<int16_t>(Word(source + off + 2));
		i.value = static_cast<int32_t>(off) + 2 + disp;
	}
	else if ((w & 0xF000) == 0x7000)
	{
		i.kind = Kind::Moveq;
		i.value = static_cast<int8_t>(w);
		i.flags = kNZVC;
	}
	else if ((w & 0xF000) == 0x2000)
	{
		i.kind = Kind::Move;
		i.flags = kNZVC;
	}
	else
	{
		i.kind = Kind::Alu;
		const bool quick = (w & 0xF000) == 0x5000;
		const bool cmp = (w & 0xF000) == 0xB000;
		i.op = (quick ? !(w & 0x0100) : (w & 0xF000) == 0xD000) ? SLJIT_ADD32 : SLJIT_SUB32;
		i.flags = cmp ? kNZVC : kAll;
		i.store = !cmp;
		if (quick)
		{
			i.immediate = true;
			i.value = i.dst ? i.dst : 8;
			i.dst = w & 7;
		}
	}
	return i;
}

bool IsBranch(const Insn& i)
{
	return i.kind == Kind::Bcc || i.kind == Kind::Dbcc;
}

constexpr sljit_sw D(unsigned n) { return static_cast<sljit_sw>(offsetof(moira::Registers, d) + 4 * n); }
#define SR(flag) static_cast<sljit_sw>(offsetof(moira::Registers, sr) + offsetof(moira::StatusRegister, flag))
#define STATE(field) static_cast<sljit_sw>(offsetof(State, field))
// S0 holds the guest's registers, S1 the State
#define REG(off) SLJIT_MEM1(SLJIT_S0), (off)
#define ST(field) SLJIT_MEM1(SLJIT_S1), STATE(field)

struct Emitter
{
	sljit_compiler* const c;
	const uint32_t start;
	const uint32_t mask;
	const uint8_t* const lowmem;
	const uint32_t ninsns;
	sljit_label* loop;

	void Move(sljit_s32 op, sljit_s32 dst, sljit_sw dstw, sljit_s32 src, sljit_sw srcw)
	{
		sljit_emit_op1(c, op, dst, dstw, src, srcw);
	}

	void StoreByte(sljit_sw off, sljit_s32 src, sljit_sw srcw) { Move(SLJIT_MOV_U8, REG(off), src, srcw); }

	// The host condition of the operation before, as a flag
	void StoreCondition(sljit_s32 type, uint8_t need, uint8_t flag, sljit_sw off, uint8_t also = 0, sljit_sw also_off = 0)
	{
		sljit_emit_op_flags(c, SLJIT_MOV32, SLJIT_R3, 0, type);
		if (need & flag)
			StoreByte(off, SLJIT_R3, 0);
		if (need & also)
			StoreByte(also_off, SLJIT_R3, 0);
	}

	// N, from the result in R2
	void StoreSign(uint8_t need)
	{
		if (!(need & kN))
			return;
		sljit_emit_op2(c, SLJIT_LSHR32, SLJIT_R3, 0, SLJIT_R2, 0, SLJIT_IMM, 31);
		StoreByte(SR(n), SLJIT_R3, 0);
	}

	void Moveq(const Insn& i)
	{
		Move(SLJIT_MOV32, REG(D(i.dst)), SLJIT_IMM, i.value);
		if (i.flags & kN)
			StoreByte(SR(n), SLJIT_IMM, i.value < 0);
		if (i.flags & kZ)
			StoreByte(SR(z), SLJIT_IMM, i.value == 0);
		ClearVC(i.flags);
	}

	void ClearVC(uint8_t need)
	{
		if (need & kV)
			StoreByte(SR(v), SLJIT_IMM, 0);
		if (need & kC)
			StoreByte(SR(c), SLJIT_IMM, 0);
	}

	void MoveLong(const Insn& i)
	{
		Move(SLJIT_MOV32, SLJIT_R2, 0, REG(D(i.src)));
		Move(SLJIT_MOV32, REG(D(i.dst)), SLJIT_R2, 0);
		if (i.flags & kZ)
		{
			sljit_emit_op2u(c, SLJIT_SUB32 | SLJIT_SET_Z, SLJIT_R2, 0, SLJIT_IMM, 0);
			StoreCondition(SLJIT_EQUAL, i.flags, kZ, SR(z));
		}
		StoreSign(i.flags);
		ClearVC(i.flags);
	}

	// SLJIT gives Z and one other condition per operation, so C and V each take one more
	void Alu(const Insn& i)
	{
		Move(SLJIT_MOV32, SLJIT_R0, 0, REG(D(i.dst)));
		if (i.immediate)
			Move(SLJIT_MOV32, SLJIT_R1, 0, SLJIT_IMM, i.value);
		else
			Move(SLJIT_MOV32, SLJIT_R1, 0, REG(D(i.src)));
		if (i.flags & (kC | kX))
		{
			sljit_emit_op2u(c, i.op | SLJIT_SET_CARRY, SLJIT_R0, 0, SLJIT_R1, 0);
			StoreCondition(SLJIT_CARRY, i.flags, kC, SR(c), kX, SR(x));
		}
		if (i.flags & kV)
		{
			sljit_emit_op2u(c, i.op | SLJIT_SET_OVERFLOW, SLJIT_R0, 0, SLJIT_R1, 0);
			StoreCondition(SLJIT_OVERFLOW, i.flags, kV, SR(v));
		}
		sljit_emit_op2(c, i.op | SLJIT_SET_Z, SLJIT_R2, 0, SLJIT_R0, 0, SLJIT_R1, 0);
		if (i.flags & kZ)
			StoreCondition(SLJIT_EQUAL, i.flags, kZ, SR(z));
		StoreSign(i.flags);
		if (i.store)
			Move(SLJIT_MOV32, REG(D(i.dst)), SLJIT_R2, 0);
	}

	// A jump that is taken when the condition cc (2 to 15) is false. Each pair of conditions is one value, zero where
	// the even one holds.
	sljit_jump* UnlessCondition(unsigned cc)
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

	void Leave(uint32_t next)
	{
		Move(SLJIT_MOV32, ST(next), SLJIT_IMM, static_cast<sljit_sw>(next));
		sljit_emit_return_void(c);
	}

	void Spend(uint32_t n)
	{
		sljit_emit_op2(c, SLJIT_SUB, ST(left), ST(left), SLJIT_IMM, n);
	}

	// A taken branch, the index-th instruction of the block. The interpreter fetches the two words at the target before
	// it commits anything, so they are read first: a fault there leaves the branch to the interpreter. `commit` is what
	// the instruction changes.
	template <typename Commit> void Take(const Insn& i, uint32_t index, Commit commit)
	{
		const uint32_t target = start + static_cast<uint32_t>(i.value);
		Move(SLJIT_MOV32, ST(pc), SLJIT_IMM, static_cast<sljit_sw>(start + i.off));
		Move(SLJIT_MOV32, ST(done), SLJIT_IMM, index);
		for (uint32_t word = 0; word < 2; word++)
		{
			const uint32_t a = (target + 2 * word) & mask;
			const uint8_t* const host = a < M68K_LOWMEM_SIZE ? lowmem + a
				: reinterpret_cast<const uint8_t*>(static_cast<uintptr_t>(a));
			Move(SLJIT_MOV_U16, SLJIT_R1, 0, SLJIT_MEM0(), reinterpret_cast<sljit_sw>(host));
		}
		commit();
		Spend(index + 1);
		if (i.value == 0)
			sljit_set_label(sljit_emit_cmp(c, SLJIT_GREATER_EQUAL, ST(left), SLJIT_IMM, ninsns), loop);
		Leave(target);
	}

	void Bcc(const Insn& i, uint32_t index)
	{
		sljit_jump* const not_taken = i.cc ? UnlessCondition(i.cc) : nullptr;
		Take(i, index, [] {});
		if (not_taken)
			sljit_set_label(not_taken, sljit_emit_label(c));
	}

	void Dbcc(const Insn& i, uint32_t index)
	{
		// DBT never branches
		if (i.cc == 0)
			return;
		sljit_jump* const holds = i.cc > 1 ? UnlessCondition(i.cc ^ 1) : nullptr;
		Move(SLJIT_MOV_U16, SLJIT_R0, 0, REG(D(i.dst)));
		sljit_jump* const expired = sljit_emit_cmp(c, SLJIT_EQUAL, SLJIT_R0, 0, SLJIT_IMM, 0);
		Take(i, index, [&] {
			sljit_emit_op2(c, SLJIT_SUB, SLJIT_R0, 0, SLJIT_R0, 0, SLJIT_IMM, 1);
			Move(SLJIT_MOV_U16, REG(D(i.dst)), SLJIT_R0, 0);
		});
		sljit_set_label(expired, sljit_emit_label(c));
		Move(SLJIT_MOV_U16, REG(D(i.dst)), SLJIT_IMM, 0xFFFF);
		if (holds)
			sljit_set_label(holds, sljit_emit_label(c));
	}
};
}

size_t Translate(Block& b, uint32_t mask, const uint8_t* lowmem, void* pool, void* buffer, size_t size)
{
	const uint32_t at = b.pc & mask;
	uint32_t have = 0;
	// the source up to `end` bytes, short of the end of the address space
	const auto read = [&](uint32_t end) {
		for (; have < end; have += 2)
			if (static_cast<uint64_t>(at) + have + 2 > static_cast<uint64_t>(mask) + 1
				|| !m68k_guarded_copy(b.source + have, reinterpret_cast<const void*>(static_cast<uintptr_t>(at + have)), 2))
				return false;
		return true;
	};

	Insn insns[kMaxInsns];
	uint32_t n = 0;
	uint32_t off = 0;
	while (n < kMaxInsns && read(off + 2))
	{
		const uint32_t length = Length(Word(b.source + off));
		if (!length || !read(off + length + 4))
			break;
		const Insn i = Decode(b.source, off);
		if (IsBranch(i) && (i.value & 1))
			break;
		insns[n++] = i;
		off += length;
		if (i.kind == Kind::Bcc && i.cc == 0)
			break;
	}
	b.code = nullptr;
	b.ninsns = n;
	b.nbytes = n ? off + 4 : have ? 2 : 0;
	if (!n)
		return 0;

	// a flag that is written again before anything reads it need not be written; a branch is an exit, which reads all
	uint8_t live = kAll;
	for (uint32_t k = n; k-- > 0;)
	{
		if (IsBranch(insns[k]))
			live = kAll;
		const uint8_t writes = insns[k].flags;
		insns[k].flags &= live;
		live &= static_cast<uint8_t>(~writes);
	}

	sljit_compiler* const c = sljit_create_compiler(pool);
	if (!c)
		return 0;
	sljit_emit_enter(c, 0, SLJIT_ARGS2V(P, P), 4, 2, 0);
	Emitter e { c, b.pc, mask, lowmem, n, sljit_emit_label(c) };
	for (uint32_t k = 0; k < n; k++)
	{
		const Insn& i = insns[k];
		switch (i.kind)
		{
			case Kind::Moveq: e.Moveq(i); break;
			case Kind::Move: e.MoveLong(i); break;
			case Kind::Alu: e.Alu(i); break;
			case Kind::Bcc: e.Bcc(i, k); break;
			case Kind::Dbcc: e.Dbcc(i, k); break;
		}
	}
	// the end of the block, which BRA never reaches
	if (insns[n - 1].kind != Kind::Bcc || insns[n - 1].cc)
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
