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

#include <cstdint>
#include <vector>

struct m68k_trace_state
{
	static constexpr uint32_t kNumOpcodes = 4096;
	static constexpr uint32_t kOsSlots = 256;
	static constexpr uint32_t kToolboxSlots = 1024;
	static constexpr uint32_t kTotalSlots = kOsSlots + kToolboxSlots;
	static constexpr uint32_t kMaxTraps = 16384;

	uint64_t trap_counts[kNumOpcodes] {};
	uint8_t slot_status[kTotalSlots] {};
	uint32_t slot_name_off[kTotalSlots] {};
	uint8_t exact_status[kNumOpcodes] {};
	uint32_t exact_name_off[kNumOpcodes] {};
	std::vector<char> names;
	bool has_run = false;
	bool dumped = false;

	m68k_trace_state();

	void SetTraps(uint32_t entries_addr, uint32_t count);

	void RecordTrap(uint16_t opcode)
	{
		if ((opcode & 0xF000u) == 0xA000u)
			trap_counts[opcode & 0x0FFFu]++;
	}

	void Dump();

private:
	uint32_t InternGuestName(uint32_t name_addr);
	void Classify(uint16_t opcode, uint8_t* out_status, const char** out_name) const;
};

uint32_t m68k_parse_trace_env();

#endif // _MLDR_EMU_M68K_TRACE_H_
