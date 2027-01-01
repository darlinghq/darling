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

// The JIT of the 68k engine: blocks of 68020 integer code translated with SLJIT, run by m68k_ctx::Run in place of the
// interpreter. A block writes the guest's registers back after every instruction, and leaves whatever it was not built
// for to the interpreter. A block that ends goes on into the next one while that one is translated, unchanged and covered
// by the budget. One object per context; without SLJIT in the build there is none.

#ifndef _MLDR_EMU_M68K_JIT_H_
#define _MLDR_EMU_M68K_JIT_H_

#include <cstddef>
#include <cstdint>
#include <memory>

#include "Moira.h"

// emu_m68k.cpp: copies guest memory under a fault guard; false when a byte of it cannot be read
bool m68k_guarded_copy(void* dst, const void* src, size_t n);

namespace m68k_jit
{
constexpr uint32_t kMaxInsns = 64;
// a block also ends where its source is full; the interpreter has fetched 4 bytes past each instruction
constexpr uint32_t kMaxSource = 4 * kMaxInsns + 4;

// What compiled code shares with the engine
struct State
{
	// the instructions that the run's budget still allows
	uint64_t left;
	// where the program goes on after a block
	uint32_t next;
	// the instruction that a fault of the block is at, and the instructions of the pass before it
	uint32_t pc;
	uint32_t done;
	bool active;
	// a block left the machine in a state that the next one must not run in
	bool stop;
	// the context, for ReadGuest and WriteGuest
	void* engine;
};

// emu_m68k.cpp: a memory operand of 1, 2 or 4 bytes that compiled code does not access itself, as the interpreter does
uint32_t ReadGuest(void* engine, uint32_t a, uint32_t size);
void WriteGuest(void* engine, uint32_t a, uint32_t v, uint32_t size);
// emu_m68k.cpp: MOVE to SR in supervisor mode; false when the next instruction is the interpreter's
uint32_t SetSr(void* engine, uint32_t value);

using Code = void (*)(moira::Registers*, State*);

// What is known of one guest address. Far more addresses are visited than become blocks, so the visits are counted
// apart from the blocks, and two addresses that are some multiple of the blocks' number apart do not push each other out.
struct Slot
{
	uint32_t pc;
	uint16_t visits;
	// 1 + the index of pc's block; 0: none
	uint16_t block;
};

struct Block
{
	uint32_t pc;
	// 0: not translated. Without code: the instruction at pc is not one that can be compiled.
	uint32_t nbytes;
	uint32_t ninsns;
	Code code;
	// the guest's bytes that the block was translated from
	uint8_t source[kMaxSource];
};

// Translates the block at b.pc into the `size` bytes at `buffer`, with SLJIT's work memory in `pool`, and fills b.
// Returns the bytes of code.
size_t Translate(Block& b, uint32_t mask, const uint8_t* lowmem, void* pool, void* buffer, size_t size);
}

#if M68K_JIT
class M68kJit
{
public:
	// The JIT as DARLING_M68K_JIT asks for it, on unless that is 0; null then, or when no executable memory is to be had
	static std::unique_ptr<M68kJit> Create(void* engine, moira::Registers* reg, const uint8_t* lowmem);
	~M68kJit();

	// Runs the block at pc, where `opcode` is and `second` follows it, if there is one and `left` covers it, and the blocks
	// that it leads to; `next` is then where the program goes on
	bool Run(uint32_t pc, uint16_t opcode, uint16_t second, uint32_t mask, uint64_t& left, uint32_t& next);
	// Drops all blocks, and with them the code in the arena
	void Flush();
	// Ends the chain after the block that runs now
	void Stop() { m_state.stop = true; }
	// After a fault: whether the entry compare's read raised it. The block is dropped. `chained`: blocks ran before it,
	// `left` is what they left and `next` where the interpreter goes on.
	bool DroppedBlock(uint64_t& left, uint32_t& next, bool& chained);
	// After a fault: whether compiled code raised it. pc is then the instruction, and left what remained before it.
	bool Faulted(uint64_t& left, uint32_t& pc);
	void Stats(uint64_t& blocks, uint64_t& instructions) const { blocks = m_compiled; instructions = m_instructions; }
	// the blocks that were entered from the block before them
	uint64_t Links() const { return m_links; }

private:
	M68kJit(void* engine, moira::Registers* reg, const uint8_t* lowmem, uint32_t threshold);
	void Compile(m68k_jit::Block& b, uint32_t mask);
	// the translated block of pc, or null
	m68k_jit::Block* Translated(uint32_t pc) const;
	bool Unchanged(m68k_jit::Block& b, uint32_t at);

	moira::Registers* const m_reg;
	const uint8_t* const m_lowmem;
	const uint32_t m_threshold;
	m68k_jit::State m_state {};
	// left when the block was entered
	uint64_t m_entry = 0;
	uint64_t m_compiled = 0;
	uint64_t m_instructions = 0;
	uint64_t m_links = 0;
	m68k_jit::Slot* m_slots;
	// used in turn; a slot whose block has been taken since no longer finds its own pc in it
	m68k_jit::Block* m_blocks;
	size_t m_next = 0;
	// the block whose source Run is comparing
	m68k_jit::Block* m_comparing = nullptr;
	uint8_t* m_pool;
	uint8_t* m_arena;
	size_t m_used = 0;
};
#else
class M68kJit
{
public:
	static std::unique_ptr<M68kJit> Create(void*, moira::Registers*, const uint8_t*) { return nullptr; }
	bool Run(uint32_t, uint16_t, uint16_t, uint32_t, uint64_t&, uint32_t&) { return false; }
	void Flush() {}
	void Stop() {}
	bool DroppedBlock(uint64_t&, uint32_t&, bool&) { return false; }
	bool Faulted(uint64_t&, uint32_t&) { return false; }
	void Stats(uint64_t&, uint64_t&) const {}
	uint64_t Links() const { return 0; }
};
#endif

#endif // _MLDR_EMU_M68K_JIT_H_
