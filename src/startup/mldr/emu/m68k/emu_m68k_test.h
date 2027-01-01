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

#ifndef _MLDR_EMU_M68K_TEST_H_
#define _MLDR_EMU_M68K_TEST_H_

#include <stdint.h>

#include "emu_m68k.h"

#ifdef __cplusplus
extern "C" {
#endif

// What libdarling-m68k.so exports for the engine's own tests, and a guest of the host-library bridge must not call:
// emu_m68k.h, which the bridge's description (emu/hostlib/m68k.hostlib) is generated from, does not have it.

// The lowest address and the number of the blocks that the engine's operator new has returned since the library was
// loaded, for tests; the lowest address is 0 when there were none. A block below 4 GiB is a fatal error.
uint64_t m68k_alloc_lowest(void);
uint64_t m68k_alloc_count(void);

// The blocks that the context's JIT has compiled and the guest instructions it has run in them; 0 is returned, and
// nothing is stored, when the context has no JIT
uint32_t m68k_jit_stats(const m68k_ctx* ctx, uint64_t* blocks, uint64_t* instructions);
// The blocks that the context's JIT has entered from the block before them
uint64_t m68k_jit_links(const m68k_ctx* ctx);

#ifdef __cplusplus
}
#endif

#endif // _MLDR_EMU_M68K_TEST_H_
