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

// The move of the PowerPC BlockMove routines (MacMemory.cpp): a memmove that calls nothing, so that a function that
// inlines it never saves the link register in its caller's linkage area. C, so that the host test of the native copy
// call (tests/mldr/ppc_native_copy.c) runs this very code.

#ifndef _CARBONCORE_LEAFMOVE_H_
#define _CARBONCORE_LEAFMOVE_H_

#include <stddef.h>
#include <stdint.h>

// The commpage word of the shortest copy that goes to mldr's native copy call, 0 for none (also what a commpage that
// predates it holds). Mirrors PPC_COMMPAGE_NATIVE_COPY_MIN in mldr's emu_ppc_commpage.c.
#define _COMM_PAGE_NATIVE_COPY_MIN 0xffff8030u

// "sc 4" (EMU_PPC_NATIVE_COPY_LEV in mldr's emu_ppc_backend.h): the number of bytes it copied, from the front, or
// from the back if, of the blocks this call is given, d starts inside s; 0 if it left the copy to the caller. It
// changes no other register.
static inline __attribute__((always_inline)) size_t ppcNativeCopy(unsigned char* d, const unsigned char* s, size_t count)
{
	register size_t r0 __asm__("r0");
	register unsigned char* r3 __asm__("r3") = d;
	register const unsigned char* r4 __asm__("r4") = s;
	register size_t r5 __asm__("r5") = count;
	__asm__ volatile(".long 0x44000082" : "=r"(r0) : "r"(r3), "r"(r4), "r"(r5) : "memory");
	return r0;
}

// The empty asm statements keep the compiler from turning the loops back into a call to memmove.
static inline __attribute__((always_inline)) void ppcLeafMove(const void* src, void* dst, size_t count)
{
	const unsigned char* s = (const unsigned char*)src;
	unsigned char* d = (unsigned char*)dst;
	if (d == s || count == 0)
		return;

	const uint32_t native_min = *(const volatile uint32_t*)(uintptr_t)_COMM_PAGE_NATIVE_COPY_MIN;
	if (native_min != 0 && count >= native_min)
	{
		do
		{
			// decided for what is left, as the call decides it: the rest of blocks that overlapped may not overlap
			const int forward = (uintptr_t)d - (uintptr_t)s >= count;
			const size_t done = ppcNativeCopy(d, s, count);
			if (done == 0)
				break;
			if (forward)
			{
				d += done;
				s += done;
			}
			count -= done;
		} while (count >= native_min);
		if (count == 0)
			return;
	}

	const int words = (((uintptr_t)s | (uintptr_t)d | count) & 3) == 0;
	if (d < s || d >= s + count)
	{
		if (words)
		{
			for (size_t i = 0; i < count; i += 4)
			{
				*(uint32_t*)(d + i) = *(const uint32_t*)(s + i);
				__asm__ volatile("" ::: "memory");
			}
		}
		else
		{
			for (size_t i = 0; i < count; i++)
			{
				d[i] = s[i];
				__asm__ volatile("" ::: "memory");
			}
		}
	}
	else if (words)
	{
		for (size_t i = count; i > 0; i -= 4)
		{
			*(uint32_t*)(d + i - 4) = *(const uint32_t*)(s + i - 4);
			__asm__ volatile("" ::: "memory");
		}
	}
	else
	{
		for (size_t i = count; i > 0; i--)
		{
			d[i - 1] = s[i - 1];
			__asm__ volatile("" ::: "memory");
		}
	}
}

#endif // _CARBONCORE_LEAFMOVE_H_
