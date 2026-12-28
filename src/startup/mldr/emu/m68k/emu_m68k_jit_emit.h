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

// What the files of the JIT's translation share: the decoded instruction, the effective addresses and the Emitter. An
// instruction family is one file, emu_m68k_jit_<family>.cpp, with a decoder that emu_m68k_jit_emit.cpp lists in its
// table and, per decoded instruction, a function that emits its code.

#ifndef _MLDR_EMU_M68K_JIT_EMIT_H_
#define _MLDR_EMU_M68K_JIT_EMIT_H_

#include "emu_m68k_jit.h"

#include "emu_m68k.h"
#include "sljitLir.h"

namespace m68k_jit
{
enum : uint8_t { kX = 1, kN = 2, kZ = 4, kV = 8, kC = 16, kNZVC = kN | kZ | kV | kC, kAll = kX | kNZVC };

// Where an operand is: a register, the instruction, or memory at reg + index + disp
enum class Mode : uint8_t { None, Dn, An, Imm, Mem, PostInc, PreDec };

struct Ea
{
	Mode mode;
	// the register of Dn and An, or the address register of a memory operand, where -1 is none
	int8_t reg;
	// 0 to 7 are D0 to D7, 8 to 15 A0 to A7, and -1 is none
	int8_t index;
	// the whole index register, or its low word
	bool wide;
	uint8_t scale;
	// also the immediate, and the address of the absolute and pc-relative modes
	int32_t disp;
};

struct Emitter;
struct Insn;

// Emits the code of the index-th instruction of a block
using EmitFn = void (*)(Emitter& e, const Insn& i, uint32_t index);

// An instruction as its family's decoder leaves it. Translate and the liveness pass use emit, writes, reads, loads,
// stores and ends; the rest is for emit.
struct Insn
{
	EmitFn emit;
	// the flags that the instruction writes; after the liveness pass, those that have to be written
	uint8_t writes;
	// the flags that must be current when it starts: those it reads, and kAll if it can leave the block
	uint8_t reads;
	// accesses memory, so that it can fault
	bool loads;
	bool stores;
	// nothing of the block follows it
	bool ends;
	// the offset from the block's start, and of the next instruction
	uint16_t off;
	uint16_t next;
	uint16_t opcode;
	// at most 512 bytes of host code per unit, so that a block stays under kMaxCode; 0 counts as 1
	uint16_t weight;
	// the size of the operation in bytes
	uint8_t size;
	Ea from;
	Ea to;
	// for emit's own use
	int32_t op;
	int32_t value;
};

inline uint16_t Word(const uint8_t* p)
{
	return static_cast<uint16_t>(p[0] << 8 | p[1]);
}

// The guest's code from the block's start on, copied as far as it is asked for
struct Source
{
	uint8_t* const bytes;
	const uint32_t at;
	const uint32_t mask;
	uint32_t have;

	// the bytes up to `end`, short of the end of the address space and of the block's room for them
	bool Read(uint32_t end)
	{
		for (; have < end; have += 2)
			if (end > kMaxSource || static_cast<uint64_t>(at) + have + 2 > static_cast<uint64_t>(mask) + 1
				|| !m68k_guarded_copy(bytes + have, reinterpret_cast<const void*>(static_cast<uintptr_t>(at + have)), 2))
				return false;
		return true;
	}

	bool Next(uint32_t& off, uint16_t& w)
	{
		if (!Read(off + 2))
			return false;
		w = Word(bytes + off);
		off += 2;
		return true;
	}
};

constexpr unsigned Bit(unsigned mode, unsigned reg) { return 1u << (mode < 7 ? mode : 7 + reg); }
// the sets of effective addresses, as bits of Bit()
constexpr unsigned kAll12 = 0xFFF;
constexpr unsigned kDataAlterable = 0x1FD;
constexpr unsigned kMemoryAlterable = 0x1FC;
constexpr unsigned kControl = 0x7E4;

// The effective address of a mode and register field, whose extension words are at `off`, if it is one of `allowed`;
// `pc` is the block's address
bool DecodeEa(Source& s, uint32_t pc, uint32_t& off, unsigned mode, unsigned reg, unsigned size, unsigned allowed, Ea& ea);

inline bool InMemory(const Ea& ea)
{
	return ea.mode == Mode::Mem || ea.mode == Mode::PostInc || ea.mode == Mode::PreDec;
}

// A family's decoder: whether the instruction with the opcode `w` is one of its compiled ones. `off` is behind the opcode
// and moves past the extension words. `i` is zeroed, with off and opcode set.
using DecodeFn = bool (*)(Source& s, uint32_t pc, uint32_t& off, uint16_t w, Insn& i);

// The flags that the condition cc reads
constexpr uint8_t ConditionReads(unsigned cc)
{
	constexpr uint8_t pairs[8] = { 0, kC | kZ, kC, kZ, kV, kN, kN | kV, kN | kV | kZ };
	return pairs[cc >> 1];
}

constexpr sljit_sw D(unsigned n) { return static_cast<sljit_sw>(offsetof(moira::Registers, d) + 4 * n); }
constexpr sljit_sw A(unsigned n) { return static_cast<sljit_sw>(offsetof(moira::Registers, a) + 4 * n); }
// the move of an operand of 1, 2 or 4 bytes; ZeroExtend and SignExtend fill the host's word
constexpr sljit_s32 MovOf(unsigned size) { return size == 1 ? SLJIT_MOV_U8 : size == 2 ? SLJIT_MOV_U16 : SLJIT_MOV32; }
constexpr sljit_s32 ZeroExtend(unsigned size) { return size == 4 ? SLJIT_MOV_U32 : MovOf(size); }
constexpr sljit_s32 SignExtend(unsigned size) { return size == 1 ? SLJIT_MOV_S8 : size == 2 ? SLJIT_MOV_S16 : SLJIT_MOV_S32; }
#define SR(flag) static_cast<sljit_sw>(offsetof(moira::Registers, sr) + offsetof(moira::StatusRegister, flag))
#define STATE(field) static_cast<sljit_sw>(offsetof(State, field))
// S0 holds the guest's registers, S1 the State
#define REG(off) SLJIT_MEM1(SLJIT_S0), (off)
#define ST(field) SLJIT_MEM1(SLJIT_S1), STATE(field)

// the flags in the order of their bits in the CCR
constexpr struct
{
	uint8_t flag;
	sljit_sw off;
} kCcr[] = { { kC, SR(c) }, { kV, SR(v) }, { kZ, SR(z) }, { kN, SR(n) }, { kX, SR(x) } };

// An address register that the instruction has advanced but not written yet, since an access can still fault
struct Pending
{
	int reg;
	int32_t delta;
};

// the step of (An)+ and -(An): A7 stays even
inline int32_t Step(const Ea& ea, unsigned size)
{
	return static_cast<int32_t>(ea.reg == 7 && size == 1 ? 2 : size);
}

// The Emitter's registers: S0 the guest's registers, S1 the State, S2 the address of a memory operand, S3 the value that
// goes to or comes from it, S4 and S5 the emit function's own. R0 to R3 are free between calls of the Emitter; Access
// and CheckTarget clobber them, the S registers survive both.
//
// An instruction changes nothing of the guest before its last access that can fault: such a fault, and Interpret, have the
// interpreter run the whole instruction again. Flags are written after the last store.
struct Emitter
{
	sljit_compiler* const c;
	const uint32_t start;
	const uint32_t mask;
	const uint8_t* const lowmem;
	const uint32_t ninsns;
	const uint32_t nbytes;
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

	void ClearVC(uint8_t need)
	{
		if (need & kV)
			StoreByte(SR(v), SLJIT_IMM, 0);
		if (need & kC)
			StoreByte(SR(c), SLJIT_IMM, 0);
	}

	// The flags of `need` from the CCR value in src; clobbers R0
	void StoreCcr(sljit_s32 src, uint8_t need)
	{
		for (unsigned bit = 0; bit < 5; bit++)
		{
			if (!(need & kCcr[bit].flag))
				continue;
			sljit_emit_op2(c, SLJIT_LSHR32, SLJIT_R0, 0, src, 0, SLJIT_IMM, bit);
			sljit_emit_op2(c, SLJIT_AND32, SLJIT_R0, 0, SLJIT_R0, 0, SLJIT_IMM, 1);
			StoreByte(kCcr[bit].off, SLJIT_R0, 0);
		}
	}

	void Constant(sljit_s32 reg, uint32_t value)
	{
		Move(SLJIT_MOV32, reg, 0, SLJIT_IMM, static_cast<sljit_s32>(value));
	}

	void Add(sljit_s32 reg, int32_t value)
	{
		if (value)
			sljit_emit_op2(c, SLJIT_ADD32, reg, 0, reg, 0, SLJIT_IMM, value);
	}

	void AddressRegister(sljit_s32 reg, int n, const Pending& pending)
	{
		Move(SLJIT_MOV32, reg, 0, REG(A(n)));
		if (n == pending.reg)
			Add(reg, pending.delta);
	}

	// The effective address into S2, before the 24-bit mask
	void Address(const Ea& ea, unsigned size, const Pending& pending)
	{
		if (ea.reg < 0)
			Constant(SLJIT_S2, static_cast<uint32_t>(ea.disp));
		else
		{
			AddressRegister(SLJIT_S2, ea.reg, pending);
			Add(SLJIT_S2, ea.mode == Mode::PreDec ? -Step(ea, size) : ea.disp);
		}
		if (ea.index < 0)
			return;
		if (ea.index < 8)
			Move(SLJIT_MOV32, SLJIT_R1, 0, REG(D(ea.index)));
		else
			AddressRegister(SLJIT_R1, ea.index - 8, pending);
		if (!ea.wide)
			Move(SLJIT_MOV32_S16, SLJIT_R1, 0, SLJIT_R1, 0);
		if (ea.scale)
			sljit_emit_op2(c, SLJIT_SHL32, SLJIT_R1, 0, SLJIT_R1, 0, SLJIT_IMM, ea.scale);
		sljit_emit_op2(c, SLJIT_ADD32, SLJIT_S2, 0, SLJIT_S2, 0, SLJIT_R1, 0);
	}

	// Loads S3 from, or stores it to, the address in S2. The addresses above low memory that the access does not wrap
	// around the address space from are the host's; the engine does the rest. A store leaves the host address in S2.
	// `again` is a store of the bytes just loaded, which lie in one page: S2 is as the load left it.
	void Access(unsigned size, bool store, bool again = false)
	{
		sljit_jump* slow;
		if (again)
			slow = sljit_emit_cmp(c, SLJIT_LESS | SLJIT_32, SLJIT_S2, 0, SLJIT_IMM, M68K_LOWMEM_SIZE);
		else
		{
			if (mask != UINT32_MAX)
				sljit_emit_op2(c, SLJIT_AND32, SLJIT_S2, 0, SLJIT_S2, 0, SLJIT_IMM, static_cast<sljit_s32>(mask));
			Move(SLJIT_MOV_U32, SLJIT_S2, 0, SLJIT_S2, 0);
			sljit_emit_op2(c, SLJIT_SUB32, SLJIT_R0, 0, SLJIT_S2, 0, SLJIT_IMM, M68K_LOWMEM_SIZE);
			slow = sljit_emit_cmp(c, SLJIT_GREATER | SLJIT_32, SLJIT_R0, 0, SLJIT_IMM,
				static_cast<sljit_s32>(mask - (size - 1) - M68K_LOWMEM_SIZE));
		}
		const sljit_s32 swap = size == 2 ? SLJIT_REV_U16 : SLJIT_REV32;
		if (store)
			Move(size > 1 ? swap : SLJIT_MOV_U8, SLJIT_MEM1(SLJIT_S2), 0, SLJIT_S3, 0);
		else
			Move(size > 1 ? swap : SLJIT_MOV_U8, SLJIT_S3, 0, SLJIT_MEM1(SLJIT_S2), 0);
		sljit_jump* const done = sljit_emit_jump(c, SLJIT_JUMP);
		sljit_set_label(slow, sljit_emit_label(c));
		Move(SLJIT_MOV_P, SLJIT_R0, 0, ST(engine));
		Move(SLJIT_MOV32, SLJIT_R1, 0, SLJIT_S2, 0);
		if (store)
		{
			Move(SLJIT_MOV32, SLJIT_R2, 0, SLJIT_S3, 0);
			Constant(SLJIT_R3, size);
			sljit_emit_icall(c, SLJIT_CALL, SLJIT_ARGS4V(P, 32, 32, 32), SLJIT_IMM, SLJIT_FUNC_ADDR(WriteGuest));
			// low memory is also at its host address, where code can run
			sljit_jump* const inside = sljit_emit_cmp(c, SLJIT_LESS_EQUAL | SLJIT_32, SLJIT_S2, 0, SLJIT_IMM,
				M68K_LOWMEM_SIZE - size);
			// across the end of low memory or of the address space, to two ranges: CheckStore is told of a hit
			Constant(SLJIT_S2, start & mask);
			sljit_jump* const across = sljit_emit_jump(c, SLJIT_JUMP);
			sljit_set_label(inside, sljit_emit_label(c));
			Add(SLJIT_S2, static_cast<int32_t>(reinterpret_cast<uintptr_t>(lowmem)));
			sljit_set_label(across, sljit_emit_label(c));
		}
		else
		{
			Constant(SLJIT_R2, size);
			sljit_emit_icall(c, SLJIT_CALL, SLJIT_ARGS3(32, P, 32, 32), SLJIT_IMM, SLJIT_FUNC_ADDR(ReadGuest));
			Move(SLJIT_MOV32, SLJIT_S3, 0, SLJIT_R0, 0);
		}
		sljit_set_label(done, sljit_emit_label(c));
	}

	// S3 = the operand: Dn, the immediate, or memory, which before a store has to lie in one page. The address register
	// of a memory operand is the caller's to commit.
	void Fetch(const Insn& i, uint32_t index, const Ea& ea)
	{
		if (ea.mode == Mode::Dn)
			Move(SLJIT_MOV32, SLJIT_S3, 0, REG(D(ea.reg)));
		else if (ea.mode == Mode::Imm)
			Constant(SLJIT_S3, static_cast<uint32_t>(ea.disp));
		else
		{
			Mark(i, index);
			Address(ea, i.size, { -1, 0 });
			if (i.stores)
				OnePage(i, index, i.size);
			Access(i.size, false);
		}
	}

	void Commit(const Pending& pending)
	{
		if (pending.reg >= 0)
			sljit_emit_op2(c, SLJIT_ADD32, REG(A(pending.reg)), REG(A(pending.reg)), SLJIT_IMM, pending.delta);
	}

	static Pending Advance(const Ea& ea, unsigned size)
	{
		if (ea.mode == Mode::PostInc)
			return { ea.reg, Step(ea, size) };
		if (ea.mode == Mode::PreDec)
			return { ea.reg, -Step(ea, size) };
		return { -1, 0 };
	}

	// What the instructions that can fault leave for the replay
	void Mark(const Insn& i, uint32_t index)
	{
		Move(SLJIT_MOV32, ST(pc), SLJIT_IMM, static_cast<sljit_sw>(start + i.off));
		Move(SLJIT_MOV32, ST(done), SLJIT_IMM, index);
	}

	// Leaves the instruction, the index-th of the block, to the interpreter: the block ends before it. The interpreter
	// runs it even when it is the block's first. Its Insn must have reads = kAll or access memory.
	void Interpret(const Insn& i, uint32_t index)
	{
		Spend(index);
		Leave(start + i.off);
	}

	// Interpret unless the `bytes` at S2, at most 4096, lie in one 4 KiB page. A store can still fault after a read of
	// them succeeded (a read-only page): commit nothing before the last store.
	void OnePage(const Insn& i, uint32_t index, uint32_t bytes)
	{
		if (bytes < 2)
			return;
		sljit_emit_op2(c, SLJIT_AND32, SLJIT_R0, 0, SLJIT_S2, 0, SLJIT_IMM, 0xFFF);
		sljit_jump* const inside = sljit_emit_cmp(c, SLJIT_LESS_EQUAL | SLJIT_32, SLJIT_R0, 0, SLJIT_IMM, 0x1000 - bytes);
		Interpret(i, index);
		sljit_set_label(inside, sljit_emit_label(c));
	}

	// Before a jump to the address in S4: Interpret when it is odd, and a fault when its two words cannot be read, before
	// any commit. Clobbers S2 and S3; needs Mark before it and loads = true.
	void CheckTarget(const Insn& i, uint32_t index)
	{
		sljit_emit_op2u(c, SLJIT_AND32 | SLJIT_SET_Z, SLJIT_S4, 0, SLJIT_IMM, 1);
		sljit_jump* const even = sljit_emit_jump(c, SLJIT_ZERO);
		Interpret(i, index);
		sljit_set_label(even, sljit_emit_label(c));
		for (int32_t word = 0; word < 4; word += 2)
		{
			Move(SLJIT_MOV32, SLJIT_S2, 0, SLJIT_S4, 0);
			Add(SLJIT_S2, word);
			Access(2, false);
		}
	}

	// Leaves the block for the address in S4, the index-th instruction done
	void Jump(uint32_t index)
	{
		Spend(index + 1);
		Move(SLJIT_MOV32, ST(next), SLJIT_S4, 0);
		sljit_emit_return_void(c);
	}

	// Leaves the block when the `size` bytes stored at S2, as a store by Access leaves it, have hit the block's source,
	// whose instructions are then not those compiled. After the instruction's last commit.
	void CheckStore(const Insn& i, uint32_t index, uint32_t size)
	{
		sljit_emit_op2(c, SLJIT_SUB32, SLJIT_R0, 0, SLJIT_S2, 0, SLJIT_IMM,
			static_cast<sljit_s32>((start & mask) - (size - 1)));
		sljit_jump* const missed = sljit_emit_cmp(c, SLJIT_GREATER_EQUAL | SLJIT_32, SLJIT_R0, 0, SLJIT_IMM,
			static_cast<sljit_s32>(nbytes + size - 1));
		Spend(index + 1);
		Leave(start + i.next);
		sljit_set_label(missed, sljit_emit_label(c));
	}

	// N and Z of the `size` bytes in src, V and C clear; clobbers R2 and R3
	void TestFlags(sljit_s32 src, unsigned size, uint8_t need);

	// A jump that is taken when the condition cc (2 to 15) is false
	sljit_jump* UnlessCondition(unsigned cc);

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
		Mark(i, index);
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
};
}

#endif // _MLDR_EMU_M68K_JIT_EMIT_H_
