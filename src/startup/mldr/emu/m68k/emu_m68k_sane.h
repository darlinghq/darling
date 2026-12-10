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

#ifndef _MLDR_EMU_M68K_SANE_H_
#define _MLDR_EMU_M68K_SANE_H_

#include <cstdint>

struct M68kSaneIO
{
	uint8_t (*read8)(void*, uint32_t);
	uint16_t (*read16)(void*, uint32_t);
	uint32_t (*read32)(void*, uint32_t);
	void (*write8)(void*, uint32_t, uint8_t);
	void (*write16)(void*, uint32_t, uint16_t);
	void (*write32)(void*, uint32_t, uint32_t);
	void* ctx;
};

// Serves SANE Pack4 (_FP68K, 0xA9EB) T6a arithmetic and comparison operations on Moira's FpuEnv.
// Returns true if the call was handled (updating pc, sp, ccr, d0 and guest memory); returns false
// if the opword is unimplemented (e.g. T6b/invalid) or an enabled SANE halt applies, leaving all
// guest registers and memory untouched so the engine falls through to M68K_EVENT_NATIVE.
bool m68k_sane_pack4(const M68kSaneIO& io, uint32_t& pc, uint32_t& sp, uint8_t& ccr, uint32_t& d0);

#endif // _MLDR_EMU_M68K_SANE_H_
