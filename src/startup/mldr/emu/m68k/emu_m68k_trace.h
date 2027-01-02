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

#ifndef _MLDR_EMU_M68K_TRACE_H_
#define _MLDR_EMU_M68K_TRACE_H_

#include "emu_m68k.h"

#include <cstddef>
#include <cstdint>
#include <time.h>
#include <vector>

struct m68k_lowmem_hit
{
	uint32_t addr;
	uint32_t first_pc;
	uint64_t count;
	uint8_t size;
};

struct m68k_trace_state
{
	static constexpr uint32_t kNumOpcodes = 4096;
	static constexpr uint32_t kOsSlots = 256;
	static constexpr uint32_t kToolboxSlots = 1024;
	static constexpr uint32_t kTotalSlots = kOsSlots + kToolboxSlots;
	static constexpr uint32_t kMaxTraps = M68K_TRACE_MAX_TRAPS;

	uint64_t trap_counts[kNumOpcodes] {};
	uint8_t lowmem_known[M68K_LOWMEM_SIZE / 8] {};
	uint8_t slot_status[kTotalSlots] {};
	uint32_t slot_name_off[kTotalSlots] {};
	uint8_t exact_status[kNumOpcodes] {};
	uint32_t exact_name_off[kNumOpcodes] {};
	std::vector<char> names;
	std::vector<m68k_lowmem_hit> lowmem_hits;
	std::vector<int32_t> lowmem_buckets;
	bool has_run = false;
	bool dumped = false;
	uint64_t traps_recorded = 0;
	uint64_t traps_dumped = 0;
	timespec last_dump {};
	const uintptr_t base;

	// base is the host address of the guest's address 0 (m68k_create_window): the guest tables are read through it
	explicit m68k_trace_state(uintptr_t base);

	void SetLowmemMap(uint32_t bitmap_addr, uint32_t bitmap_bytes);
	void SetTraps(uint32_t entries_addr, uint32_t count);

	void RecordTrap(uint16_t opcode)
	{
		if ((opcode & 0xF000u) == 0xA000u)
		{
			trap_counts[opcode & 0x0FFFu]++;
			traps_recorded++;
		}
	}

	bool IsKnownLowmem(uint32_t addr, size_t size) const
	{
		uint32_t end = addr + static_cast<uint32_t>(size);
		if (end > M68K_LOWMEM_SIZE)
			end = M68K_LOWMEM_SIZE;
		for (uint32_t b = addr; b < end; b++)
		{
			if ((lowmem_known[b >> 3] & (1u << (b & 7))) == 0)
				return false;
		}
		return true;
	}

	void RecordLowmemRead(uint32_t addr, uint8_t size, uint32_t pc);
	void Dump();
	// Writes a snapshot when M68K_TRACE_SNAPSHOT_SECONDS have passed since the last one and traps were recorded since:
	// a program that never quits (or is killed) leaves its trace. Snapshots are cumulative.
	void DumpIfDue();

private:
	uint32_t InternGuestName(uint32_t name_addr);
	void Classify(uint16_t opcode, uint8_t* out_status, const char** out_name) const;
	void MarkLowmemRange(uint32_t start, uint32_t size);
	void RehashLowmem(size_t new_cap);
};

uint32_t m68k_parse_trace_env();

#endif // _MLDR_EMU_M68K_TRACE_H_
