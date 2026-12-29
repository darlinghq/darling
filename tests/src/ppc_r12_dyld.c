/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Lubos Dolezel
 *
 * Darling is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Darling is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Darling.  If not, see <http://www.gnu.org/licenses/>.
 */

/*
 * The 32-bit PowerPC ABI sets r12 to the target of an indirect branch. dyld
 * branches into the program itself at its entry point and on the first call of a
 * lazily bound symbol; both must arrive with r12 set, as later calls through the
 * symbol stub do. The program is linked with -e _entry, which keeps r12 and goes
 * on to the start() of crt1.
 */

#include <stdint.h>
#include <stdio.h>

extern uintptr_t probe(void); /* returns r12, from ppc_r12_dylib.c */
extern void entry(void);
__attribute__((used)) static uintptr_t entry_r12;

__asm__(".text\n"
	".align 2\n"
	".globl _entry\n"
	"_entry:\n"
	"	lis r9, ha16(_entry_r12)\n"
	"	stw r12, lo16(_entry_r12)(r9)\n"
	"	b start\n");

int main(void)
{
	uintptr_t first, second, target;

	first = probe();
	second = probe();
	target = (uintptr_t) probe;

	printf("entry point: r12 %#lx, target %p\n", (unsigned long) entry_r12, (void*) entry);
	printf("lazy binding: r12 %#lx, then %#lx, target %#lx\n",
		(unsigned long) first, (unsigned long) second, (unsigned long) target);
	if (entry_r12 != (uintptr_t) entry || first != target || second != target)
	{
		printf("FAIL\n");
		return 1;
	}
	printf("PASS\n");
	return 0;
}
