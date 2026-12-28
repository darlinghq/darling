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

// The JIT's memory and its cache of blocks: a direct-mapped table keyed by the guest pc. All of it is allocated with the
// context, above 4 GiB like the rest of the engine's memory, so a run allocates nothing.

#include "emu_m68k_jit.h"

#include <atomic>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>

#include <sys/mman.h>

#include "emu_m68k.h"

namespace
{
constexpr size_t kBlocks = 4096;
constexpr size_t kSlots = 32768;
constexpr size_t kPool = 256 * 1024;
constexpr size_t kArena = 1024 * 1024;
// more than any block's code takes; with less left, the arena starts over
constexpr size_t kMaxCode = 32 * 1024;
// a multiple of every host's page size, so that the arena's protection covers no other block of operator new
constexpr std::align_val_t kArenaAlign { 65536 };
constexpr uint32_t kVisits = 16;

struct Pool
{
	size_t used;
};
}

// SLJIT_MALLOC (sljitConfigPre.h): a bump allocator in the context's pool, which Compile empties
extern "C" void* m68k_jit_malloc(size_t size, void* pool)
{
	auto* p = static_cast<Pool*>(pool);
	const size_t at = (p->used + 15) & ~size_t { 15 };
	if (size > kPool - at)
		return nullptr;
	p->used = at + size;
	return static_cast<uint8_t*>(pool) + at;
}

// Addresses that are less than 64 KB apart and share their upper half have slots of their own
static size_t SlotOf(uint32_t pc)
{
	return ((pc >> 1) ^ (pc >> 16)) % kSlots;
}

std::unique_ptr<M68kJit> M68kJit::Create(void* engine, moira::Registers* reg, const uint8_t* lowmem)
{
	const char* env = std::getenv("DARLING_M68K_JIT");
	if (env && !std::strcmp(env, "0"))
		return nullptr;
	const bool eager = env && !std::strcmp(env, "eager");
	if (env && env[0] && !eager && std::strcmp(env, "1"))
		std::fprintf(stderr, "libdarling-m68k: DARLING_M68K_JIT=%s is not 0, 1 or eager: the default, 1, is used\n", env);
	std::unique_ptr<M68kJit> jit(new M68kJit(engine, reg, lowmem, eager ? 1 : kVisits));
	if (mprotect(jit->m_arena, kArena, PROT_READ | PROT_WRITE | PROT_EXEC) != 0)
	{
		// every context asks; once is enough to tell
		static std::atomic_flag told = ATOMIC_FLAG_INIT;
		if (!told.test_and_set())
			std::fprintf(stderr, "libdarling-m68k: no executable memory (%s): the JIT is off\n", std::strerror(errno));
		return nullptr;
	}
	return jit;
}

M68kJit::M68kJit(void* engine, moira::Registers* reg, const uint8_t* lowmem, uint32_t threshold)
	: m_reg(reg), m_lowmem(lowmem), m_threshold(threshold), m_slots(new m68k_jit::Slot[kSlots]()),
	  m_blocks(new m68k_jit::Block[kBlocks]()),
	  m_pool(new uint8_t[kPool]), m_arena(static_cast<uint8_t*>(::operator new(kArena, kArenaAlign)))
{
	m_state.engine = engine;
}

M68kJit::~M68kJit()
{
	delete[] m_slots;
	delete[] m_blocks;
	delete[] m_pool;
	::operator delete(m_arena, kArenaAlign);
}

void M68kJit::Flush()
{
	std::memset(m_slots, 0, kSlots * sizeof(*m_slots));
	for (size_t i = 0; i < kBlocks; i++)
		m_blocks[i].nbytes = 0;
	m_next = m_used = 0;
}

void M68kJit::Compile(m68k_jit::Block& b, uint32_t mask)
{
	reinterpret_cast<Pool*>(m_pool)->used = sizeof(Pool);
	const size_t size = m68k_jit::Translate(b, mask, m_lowmem, m_pool, m_arena + m_used, kArena - m_used);
	m_used += (size + 15) & ~size_t { 15 };
	m_compiled += b.code != nullptr;
}

bool M68kJit::Run(uint32_t pc, uint16_t opcode, uint16_t second, uint32_t mask, uint64_t& left, uint32_t& next)
{
	// code in the low-memory block is never compiled: it can also be written through its alias in the block
	const uint32_t at = pc & mask;
	if ((pc & 1) || at < M68K_LOWMEM_SIZE)
		return false;
	m68k_jit::Slot* s = &m_slots[SlotOf(pc)];
	if (s->pc != pc)
		*s = { pc, 0, 0 };
	m68k_jit::Block* found = Translated(pc);
	if (found && (found->code ? !Unchanged(*found, at) : opcode != (found->source[0] << 8 | found->source[1])))
	{
		found->nbytes = 0;
		found = nullptr;
	}
	// the block was dropped, or has been taken for another address: the visits start again
	if (!found && s->block)
		s->visits = s->block = 0;
	if (!found)
	{
		if (++s->visits < m_threshold)
			return false;
		if (kArena - m_used < kMaxCode)
		{
			Flush();
			s->pc = pc;
		}
		found = &m_blocks[m_next];
		s->block = static_cast<uint16_t>(m_next + 1);
		m_next = (m_next + 1) % kBlocks;
		found->pc = pc;
		found->nbytes = 0;
		Compile(*found, mask);
	}
	m68k_jit::Block& b = *found;
	// the interpreter runs the two words that it has fetched, which a store may have changed since
	if (!b.nbytes || !b.code || left < b.ninsns || opcode != (b.source[0] << 8 | b.source[1])
		|| second != (b.source[2] << 8 | b.source[3]))
		return false;
	m_entry = m_state.left = left;
	m_state.stop = false;
	m_state.active = true;
	for (const m68k_jit::Block* n = &b;;)
	{
		const uint64_t before = m_state.left;
		n->code(m_reg, &m_state);
		if (m_state.left == before || m_state.stop)
			break;
		// On into the next block where Run would run it too; anything else is Run's. A slot with a translation is one that
		// Run accepted under this mask (Flush at a change), so its pc is even and not in low memory.
		const uint32_t to = m_state.next;
		m68k_jit::Block* const t = Translated(to);
		if (!t || !t->code || m_state.left < t->ninsns || !Unchanged(*t, to & mask))
			break;
		m_links++;
		n = t;
	}
	m_state.active = false;
	// the first instruction was left to the interpreter
	if (m_state.left == m_entry)
		return false;
	m_instructions += m_entry - m_state.left;
	left = m_state.left;
	next = m_state.next;
	return true;
}

m68k_jit::Block* M68kJit::Translated(uint32_t pc) const
{
	const m68k_jit::Slot& s = m_slots[SlotOf(pc)];
	if (s.pc != pc || !s.block)
		return nullptr;
	m68k_jit::Block& b = m_blocks[s.block - 1];
	return b.pc == pc && b.nbytes ? &b : nullptr;
}

// read in place, under the run's fault guard: a fault goes on at DroppedBlock
bool M68kJit::Unchanged(m68k_jit::Block& b, uint32_t at)
{
	m_comparing = &b;
	std::atomic_signal_fence(std::memory_order_seq_cst);
	const bool same = !std::memcmp(reinterpret_cast<const void*>(static_cast<uintptr_t>(at)), b.source, b.nbytes);
	std::atomic_signal_fence(std::memory_order_seq_cst);
	m_comparing = nullptr;
	return same;
}

bool M68kJit::DroppedBlock(uint64_t& left, uint32_t& next, bool& chained)
{
	if (!m_comparing)
		return false;
	m_comparing->nbytes = 0;
	m_comparing = nullptr;
	// active only between the blocks of a chain
	chained = m_state.active;
	if (chained)
	{
		m_state.active = false;
		left = m_state.left;
		m_instructions += m_entry - left;
		next = m_state.next;
	}
	return true;
}

bool M68kJit::Faulted(uint64_t& left, uint32_t& pc)
{
	if (!m_state.active)
		return false;
	m_state.active = false;
	left = m_state.left - m_state.done;
	m_instructions += m_entry - left;
	pc = m_state.pc;
	return true;
}
