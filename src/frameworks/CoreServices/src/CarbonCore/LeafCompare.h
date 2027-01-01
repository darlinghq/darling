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

// The comparison of screen memory with its shadow (HIToolbox's ClassicScreen.c), with mldr's native compare call for
// PowerPC programs. C, so that the host test of the call (tests/mldr/ppc_native_copy.c) runs this very code.

#ifndef _CARBONCORE_LEAFCOMPARE_H_
#define _CARBONCORE_LEAFCOMPARE_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#if defined(__ppc__) && !defined(__ppc64__)
// The commpage word of the shortest comparison that goes to mldr's native compare call, 0 for none (also what a
// commpage that predates it holds). Mirrors PPC_COMMPAGE_NATIVE_COMPARE_MIN in mldr's emu_ppc_commpage.c.
#define _COMM_PAGE_NATIVE_COMPARE_MIN 0xffff8034u

// "sc 5" (EMU_PPC_NATIVE_COMPARE_LEV in mldr's emu_ppc_backend.h): the number of equal bytes from the start of the
// piece it compared, or 0xffffffff if it left the comparison to the caller. It changes no other register.
static inline __attribute__((always_inline)) size_t ppcNativeCompare(const uint8_t* a, const uint8_t* b, size_t length)
{
	register size_t r0 __asm__("r0");
	register const uint8_t* r3 __asm__("r3") = a;
	register const uint8_t* r4 __asm__("r4") = b;
	register size_t r5 __asm__("r5") = length;
	__asm__ volatile(".long 0x440000a2" : "=r"(r0) : "r"(r3), "r"(r4), "r"(r5) : "memory");
	return r0;
}
#endif

// The number of leading bytes that the native call found equal; the caller compares from there itself. 0 without it.
static inline size_t leafNativeEqualPrefix(const uint8_t* a, const uint8_t* b, size_t length)
{
	size_t equal = 0;
#if defined(__ppc__) && !defined(__ppc64__)
	const uint32_t native_min = *(const volatile uint32_t*)(uintptr_t)_COMM_PAGE_NATIVE_COMPARE_MIN;
	while (native_min != 0 && length - equal >= native_min)
	{
		const size_t found = ppcNativeCompare(a + equal, b + equal, length - equal);
		if (found == 0 || found == 0xffffffffu)
			break;
		equal += found;
	}
#else
	(void)a;
	(void)b;
	(void)length;
#endif
	return equal;
}

// Words at a time when both are aligned for it: this runs over the whole screen at each call the program makes, and the
// library's byte comparison is several times slower than the words.
static inline bool leafWordsEqual(const uint8_t* a, const uint8_t* b, size_t length)
{
	if ((((uintptr_t)a | (uintptr_t)b | length) & 3) != 0)
		return __builtin_memcmp(a, b, length) == 0;

	const uint32_t* wa = (const uint32_t*)a;
	const uint32_t* wb = (const uint32_t*)b;
	size_t words = length / 4, i = 0;

	for (; i + 4 <= words; i += 4)
	{
		if ((wa[i] ^ wb[i]) | (wa[i + 1] ^ wb[i + 1]) | (wa[i + 2] ^ wb[i + 2]) | (wa[i + 3] ^ wb[i + 3]))
			return false;
	}
	for (; i < words; i++)
	{
		if (wa[i] != wb[i])
			return false;
	}
	return true;
}

// The first row from y on in which two blocks of the same layout differ, or height. The native call passes over the
// equal rows of the rest of the block at once. Always inlined: else every differing row pays the loop's setup again.
static inline __attribute__((always_inline)) int leafNextDifferentRow(const uint8_t* a, const uint8_t* b, size_t rowBytes,
	int y, int height)
{
	// the call only after two equal rows: where rows differ often, it costs more than the word loop
	for (int equal = 0; y < height; y++)
	{
		const size_t at = (size_t)y * rowBytes;
		if (!leafWordsEqual(a + at, b + at, rowBytes))
			break;
		if (++equal == 2)
		{
			const size_t next = at + rowBytes;
			y += (int)(leafNativeEqualPrefix(a + next, b + next, (size_t)(height - y - 1) * rowBytes) / rowBytes);
			equal = 0;
		}
	}
	return y;
}

#endif // _CARBONCORE_LEAFCOMPARE_H_
