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

enum class Kind : uint8_t { Move, Alu, Bcc, Dbcc };

// Where an operand of a Move is: a register, the instruction, or memory at reg + index + disp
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

struct Insn
{
	Kind kind;
	// Move is MOVE, MOVEA, MOVEQ, LEA, PEA, CLR and TST: the size in bytes, the operands, and whether the source is
	// the address of src and not what is there
	uint8_t size;
	bool address;
	Ea from;
	Ea to;
	// Alu and Dbcc
	uint8_t dst;
	uint8_t src;
	// the condition of Bcc (0 is BRA) and DBcc
	uint8_t cc;
	// the flags that the instruction writes; after the liveness pass, those that have to be written
	uint8_t flags;
	// the offset from the block's start, and of the next instruction
	uint16_t off;
	uint16_t next;
	// Alu: SLJIT_ADD32 or SLJIT_SUB32, with a register or an immediate source, and whether the result is kept
	int32_t op;
	bool immediate;
	bool store;
	// Alu's immediate, or the branch target's offset from the block's start
	int32_t value;
};

uint16_t Word(const uint8_t* p)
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
constexpr unsigned kControl = 0x7E4;

// The effective address of a mode and register field, whose extension words are at `off`; `pc` is the block's address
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

// MOVE, MOVEA, LEA, PEA, CLR and TST
bool DecodeMove(Source& s, uint32_t pc, uint32_t& off, uint16_t w, Insn& i)
{
	const unsigned mode = (w >> 3) & 7;
	const unsigned reg = w & 7;
	const unsigned other = (w >> 9) & 7;
	i.kind = Kind::Move;
	i.flags = kNZVC;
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
		i.flags = 0;
		i.to = { Mode::An, static_cast<int8_t>(other), -1, false, 0, 0 };
		return i.size != 1;
	}
	i.size = 4;
	if ((w & 0xF1C0) == 0x41C0 || (w & 0xFFC0) == 0x4840)
	{
		const bool lea = (w & 0x0100) != 0;
		i.flags = 0;
		i.address = true;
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

bool InMemory(const Ea& ea)
{
	return ea.mode == Mode::Mem || ea.mode == Mode::PostInc || ea.mode == Mode::PreDec;
}

bool Loads(const Insn& i)
{
	return i.kind == Kind::Move && !i.address && InMemory(i.from);
}

bool Stores(const Insn& i)
{
	return i.kind == Kind::Move && InMemory(i.to);
}

// The instruction at `off`, which moves past it; false for one that is not compiled or cannot be read
bool Decode(Source& s, uint32_t pc, uint32_t& off, Insn& i)
{
	i = {};
	i.off = static_cast<uint16_t>(off);
	uint16_t w;
	if (!s.Next(off, w))
		return false;
	i.dst = (w >> 9) & 7;
	i.src = w & 7;
	i.cc = (w >> 8) & 15;
	const bool dbcc = (w & 0xF0F8) == 0x50C8;
	if (dbcc || (w & 0xF000) == 0x6000)
	{
		// without BSR and the 32-bit displacement
		if (!dbcc && (i.cc == 1 || (w & 0xFF) == 0xFF))
			return false;
		i.kind = dbcc ? Kind::Dbcc : Kind::Bcc;
		if (dbcc)
			i.dst = w & 7;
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
	}
	else if ((w & 0xF100) == 0x7000)
	{
		i.kind = Kind::Move;
		i.size = 4;
		i.from = { Mode::Imm, 0, -1, false, 0, static_cast<int8_t>(w) };
		i.to = { Mode::Dn, static_cast<int8_t>(i.dst), -1, false, 0, 0 };
		i.flags = kNZVC;
	}
	// ADD.L, SUB.L, CMP.L Dn,Dn; ADDQ.L, SUBQ.L #,Dn
	else if ((w & 0xF1F8) == 0xD080 || (w & 0xF1F8) == 0x9080 || (w & 0xF1F8) == 0xB080 || (w & 0xF0F8) == 0x5080)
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
	else if (!DecodeMove(s, pc, off, w, i))
		return false;
	i.next = static_cast<uint16_t>(off);
	return true;
}

bool IsBranch(const Insn& i)
{
	return i.kind == Kind::Bcc || i.kind == Kind::Dbcc;
}

constexpr sljit_sw D(unsigned n) { return static_cast<sljit_sw>(offsetof(moira::Registers, d) + 4 * n); }
constexpr sljit_sw A(unsigned n) { return static_cast<sljit_sw>(offsetof(moira::Registers, a) + 4 * n); }
#define SR(flag) static_cast<sljit_sw>(offsetof(moira::Registers, sr) + offsetof(moira::StatusRegister, flag))
#define STATE(field) static_cast<sljit_sw>(offsetof(State, field))
// S0 holds the guest's registers, S1 the State
#define REG(off) SLJIT_MEM1(SLJIT_S0), (off)
#define ST(field) SLJIT_MEM1(SLJIT_S1), STATE(field)

// An address register that the instruction has advanced but not written yet, since an access can still fault
struct Pending
{
	int reg;
	int32_t delta;
};

// the step of (An)+ and -(An): A7 stays even
int32_t Step(const Ea& ea, unsigned size)
{
	return static_cast<int32_t>(ea.reg == 7 && size == 1 ? 2 : size);
}

// S2 is the address of a memory operand, S3 the value of a Move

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
	void Access(unsigned size, bool store)
	{
		if (mask != UINT32_MAX)
			sljit_emit_op2(c, SLJIT_AND32, SLJIT_S2, 0, SLJIT_S2, 0, SLJIT_IMM, static_cast<sljit_s32>(mask));
		Move(SLJIT_MOV_U32, SLJIT_S2, 0, SLJIT_S2, 0);
		sljit_emit_op2(c, SLJIT_SUB32, SLJIT_R0, 0, SLJIT_S2, 0, SLJIT_IMM, M68K_LOWMEM_SIZE);
		sljit_jump* const slow = sljit_emit_cmp(c, SLJIT_GREATER | SLJIT_32, SLJIT_R0, 0, SLJIT_IMM,
			static_cast<sljit_s32>(mask - (size - 1) - M68K_LOWMEM_SIZE));
		const sljit_s32 mov = size == 1 ? SLJIT_MOV_U8 : size == 2 ? SLJIT_MOV_U16 : SLJIT_MOV32;
		const sljit_s32 swap = size == 2 ? SLJIT_REV_U16 : SLJIT_REV32;
		if (store)
		{
			if (size > 1)
				Move(swap, SLJIT_R0, 0, SLJIT_S3, 0);
			Move(mov, SLJIT_MEM1(SLJIT_S2), 0, size > 1 ? SLJIT_R0 : SLJIT_S3, 0);
		}
		else
		{
			Move(mov, SLJIT_S3, 0, SLJIT_MEM1(SLJIT_S2), 0);
			if (size > 1)
				Move(swap, SLJIT_S3, 0, SLJIT_S3, 0);
		}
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

	// Leaves the block after a store that has hit its source, whose instructions are then not those compiled
	void CheckStore(const Insn& i, uint32_t index)
	{
		const uint32_t size = i.size;
		sljit_emit_op2(c, SLJIT_SUB32, SLJIT_R0, 0, SLJIT_S2, 0, SLJIT_IMM,
			static_cast<sljit_s32>((start & mask) - (size - 1)));
		sljit_jump* const missed = sljit_emit_cmp(c, SLJIT_GREATER_EQUAL | SLJIT_32, SLJIT_R0, 0, SLJIT_IMM,
			static_cast<sljit_s32>(nbytes + size - 1));
		Spend(index + 1);
		Leave(start + i.next);
		sljit_set_label(missed, sljit_emit_label(c));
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

	// A jump that is taken when the condition cc (2 to 15) is false
	sljit_jump* UnlessCondition(unsigned cc);
};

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

// N and Z of the moved value, V and C clear
void Flags(Emitter& e, const Insn& i)
{
	sljit_compiler* const c = e.c;
	const uint32_t shift = 32 - 8 * i.size;
	if (i.from.mode == Mode::Imm)
	{
		const int32_t top = static_cast<int32_t>(static_cast<uint32_t>(i.from.disp) << shift);
		if (i.flags & kN)
			e.StoreByte(SR(n), SLJIT_IMM, top < 0);
		if (i.flags & kZ)
			e.StoreByte(SR(z), SLJIT_IMM, top == 0);
	}
	else if (i.flags & (kN | kZ))
	{
		sljit_emit_op2(c, SLJIT_SHL32, SLJIT_R2, 0, SLJIT_S3, 0, SLJIT_IMM, shift);
		if (i.flags & kZ)
		{
			sljit_emit_op2u(c, SLJIT_SUB32 | SLJIT_SET_Z, SLJIT_R2, 0, SLJIT_IMM, 0);
			e.StoreCondition(SLJIT_EQUAL, i.flags, kZ, SR(z));
		}
		e.StoreSign(i.flags);
	}
	e.ClearVC(i.flags);
}

// Nothing of the guest changes until the last access is done
void MoveOperand(Emitter& e, const Insn& i, uint32_t index)
{
	if (Loads(i) || Stores(i))
		e.Mark(i, index);
	Pending source { -1, 0 };
	switch (i.from.mode)
	{
		case Mode::Dn: e.Move(SLJIT_MOV32, SLJIT_S3, 0, REG(D(i.from.reg))); break;
		case Mode::An: e.Move(SLJIT_MOV32, SLJIT_S3, 0, REG(A(i.from.reg))); break;
		case Mode::Imm: e.Constant(SLJIT_S3, static_cast<uint32_t>(i.from.disp)); break;
		default:
			e.Address(i.from, i.size, source);
			if (i.address)
				e.Move(SLJIT_MOV32, SLJIT_S3, 0, SLJIT_S2, 0);
			else
				e.Access(i.size, false);
			source = Emitter::Advance(i.from, i.size);
	}
	if (Stores(i))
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
	if (Stores(i))
		e.CheckStore(i, index);
}

// SLJIT gives Z and one other condition per operation, so C and V each take one more
void Alu(Emitter& e, const Insn& i)
{
	sljit_compiler* const c = e.c;
	e.Move(SLJIT_MOV32, SLJIT_R0, 0, REG(D(i.dst)));
	if (i.immediate)
		e.Move(SLJIT_MOV32, SLJIT_R1, 0, SLJIT_IMM, i.value);
	else
		e.Move(SLJIT_MOV32, SLJIT_R1, 0, REG(D(i.src)));
	if (i.flags & (kC | kX))
	{
		sljit_emit_op2u(c, i.op | SLJIT_SET_CARRY, SLJIT_R0, 0, SLJIT_R1, 0);
		e.StoreCondition(SLJIT_CARRY, i.flags, kC, SR(c), kX, SR(x));
	}
	if (i.flags & kV)
	{
		sljit_emit_op2u(c, i.op | SLJIT_SET_OVERFLOW, SLJIT_R0, 0, SLJIT_R1, 0);
		e.StoreCondition(SLJIT_OVERFLOW, i.flags, kV, SR(v));
	}
	sljit_emit_op2(c, i.op | SLJIT_SET_Z, SLJIT_R2, 0, SLJIT_R0, 0, SLJIT_R1, 0);
	if (i.flags & kZ)
		e.StoreCondition(SLJIT_EQUAL, i.flags, kZ, SR(z));
	e.StoreSign(i.flags);
	if (i.store)
		e.Move(SLJIT_MOV32, REG(D(i.dst)), SLJIT_R2, 0);
}

void Bcc(Emitter& e, const Insn& i, uint32_t index)
{
	sljit_compiler* const c = e.c;
	sljit_jump* const not_taken = i.cc ? e.UnlessCondition(i.cc) : nullptr;
	e.Take(i, index, [] {});
	if (not_taken)
		sljit_set_label(not_taken, sljit_emit_label(c));
}

void Dbcc(Emitter& e, const Insn& i, uint32_t index)
{
	sljit_compiler* const c = e.c;
	// DBT never branches
	if (i.cc == 0)
		return;
	sljit_jump* const holds = i.cc > 1 ? e.UnlessCondition(i.cc ^ 1) : nullptr;
	e.Move(SLJIT_MOV_U16, SLJIT_R0, 0, REG(D(i.dst)));
	sljit_jump* const expired = sljit_emit_cmp(c, SLJIT_EQUAL, SLJIT_R0, 0, SLJIT_IMM, 0);
	e.Take(i, index, [&] {
		sljit_emit_op2(c, SLJIT_SUB, SLJIT_R0, 0, SLJIT_R0, 0, SLJIT_IMM, 1);
		e.Move(SLJIT_MOV_U16, REG(D(i.dst)), SLJIT_R0, 0);
	});
	sljit_set_label(expired, sljit_emit_label(c));
	e.Move(SLJIT_MOV_U16, REG(D(i.dst)), SLJIT_IMM, 0xFFFF);
	if (holds)
		sljit_set_label(holds, sljit_emit_label(c));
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
		if (i.kind == Kind::Bcc && i.cc == 0)
			break;
	}
	b.code = nullptr;
	b.ninsns = n;
	b.nbytes = n ? off + 4 : source.have ? 2 : 0;
	if (!n)
		return 0;

	// A flag that is written again before anything reads it need not be written. What reads all of them: a branch and
	// a store, which can leave the block, and a fault, which reports the SR from before the instruction.
	uint8_t live = kAll;
	for (uint32_t k = n; k-- > 0;)
	{
		if (IsBranch(insns[k]) || Stores(insns[k]))
			live = kAll;
		const uint8_t writes = insns[k].flags;
		insns[k].flags &= live;
		live &= static_cast<uint8_t>(~writes);
		if (Loads(insns[k]) || Stores(insns[k]))
			live = kAll;
	}

	sljit_compiler* const c = sljit_create_compiler(pool);
	if (!c)
		return 0;
	sljit_emit_enter(c, 0, SLJIT_ARGS2V(P, P), 4, 4, 0);
	Emitter e { c, b.pc, mask, lowmem, n, b.nbytes, sljit_emit_label(c) };
	for (uint32_t k = 0; k < n; k++)
	{
		const Insn& i = insns[k];
		switch (i.kind)
		{
			case Kind::Move: MoveOperand(e, i, k); break;
			case Kind::Alu: Alu(e, i); break;
			case Kind::Bcc: Bcc(e, i, k); break;
			case Kind::Dbcc: Dbcc(e, i, k); break;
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
