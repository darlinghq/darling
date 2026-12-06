/*
This file is part of Darling.

Copyright (C) 2026 Lubos Dolezel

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


#ifndef _MLDR_EMU_STUB32_H_
#define _MLDR_EMU_STUB32_H_

#include <stdint.h>
#include <string.h>
#if DARLING_EMU_COMPAT32
#include "emu_compat32.h"
#endif

// A guest stub of an i386 call into mldr (an elf_calls entry, a dlsym'd host function): guest code that enters
// mldr's 32-bit dispatcher with the call's number in %eax and returns to its caller with the result. How it gets there
// is the CPU backend's: the FEX backend traps `int $0x80`, the compatibility-mode backend of x86_64 hosts makes a far
// call into 64-bit code (emu_compat32.h), since there `int $0x80` goes to the kernel.
#define EMU_STUB32_SIZE 16U

static inline void emu_write_stub32(uint8_t* dst, uint32_t nr)
{
#if DARLING_EMU_COMPAT32
	emu_compat32_write_stub(dst, nr);
#else
	dst[0] = 0xb8; // movl $nr, %eax
	memcpy(&dst[1], &nr, sizeof(nr));
	dst[5] = 0xcd; // int $0x80
	dst[6] = 0x80;
	dst[7] = 0xc3; // ret
	memset(&dst[8], 0xcc, EMU_STUB32_SIZE - 8);
#endif
}

// The same for a 32-bit PowerPC guest: the number in r0, then the Darling-private system call ("sc 1"), which the ppc
// backend answers with the same dispatchers (emu/ppc/emu_ppc.c), then a return to the caller. Big-endian.
static inline void emu_write_stub_ppc(uint8_t* dst, uint32_t nr)
{
	const uint32_t code[4] = {
		0x3c000000U | (nr >> 16),     // lis r0, nr@h
		0x60000000U | (nr & 0xffffU), // ori r0, r0, nr@l
		0x44000022U,                  // sc 1
		0x4e800020U,                  // blr
	};
	for (unsigned i = 0; i < 4; i++) {
		const uint32_t word = __builtin_bswap32(code[i]);
		memcpy(dst + i * 4, &word, 4);
	}
}

#endif // _MLDR_EMU_STUB32_H_
