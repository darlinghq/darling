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
	// The address of the engine's halt-return stub, which the halt handler returns to (Figure 23-1); 0 if there is none,
	// and then an enabled halt is not taken
	uint32_t halt_return;
};

// Serves SANE FP68K (_Pack4, 0xA9EB): arithmetic, comparisons, conversions (also to and from decimal records), class, the
// environment and the halt vector. The call's registers are in the arguments: on a true result the call is done (pc, sp, ccr and
// d0 are updated, guest memory holds the results); an enabled halt calls the halt vector. Returns false if the opword is invalid,
// leaving all guest registers and memory untouched so the engine falls through to M68K_EVENT_NATIVE.
bool m68k_sane_pack4(const M68kSaneIO& io, uint32_t& pc, uint32_t& sp, uint8_t& ccr, uint32_t& d0);

// Serves SANE Elems68K (_Pack5, 0xA9EC): logarithms, exponentials, powers, the financial functions, the trigonometric
// functions and the random number generator. Same contract as m68k_sane_pack4.
bool m68k_sane_pack5(const M68kSaneIO& io, uint32_t& pc, uint32_t& sp, uint8_t& ccr, uint32_t& d0);

// Serves SANE DecStr68K (_Pack7, 0xA9EE): the scanners str2dec and the formatter dec2str. Same contract as m68k_sane_pack4.
bool m68k_sane_pack7(const M68kSaneIO& io, uint32_t& pc, uint32_t& sp, uint8_t& ccr, uint32_t& d0);

// The return of a halt handler (the engine's halt-return stub is reached with sp at the halt frame's MISC record).
bool m68k_sane_halt_return(const M68kSaneIO& io, uint32_t& pc, uint32_t& sp, uint8_t& ccr, uint32_t& d0);

#endif // _MLDR_EMU_M68K_SANE_H_
