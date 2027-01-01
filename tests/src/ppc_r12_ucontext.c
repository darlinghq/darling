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
 * The 32-bit PowerPC ABI sets r12 to the target of an indirect call, and a
 * function that is only reached indirectly may rely on it. makecontext()'s
 * start function is such a call.
 */

#define _XOPEN_SOURCE 600

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <ucontext.h>

extern void probe(void);
static uintptr_t seen;

__attribute__((used)) static void record(uintptr_t r12)
{
	seen = r12;
}

__asm__(".text\n"
	".align 2\n"
	".globl _probe\n"
	"_probe:\n"
	"	mr r3, r12\n"
	"	b _record\n");

int main(void)
{
	static char stack[64 * 1024];
	ucontext_t back, context;

	if (getcontext(&context) != 0)
		return 1;
	context.uc_stack.ss_sp = stack;
	context.uc_stack.ss_size = sizeof(stack);
	context.uc_link = &back;
	makecontext(&context, probe, 0);
	if (swapcontext(&back, &context) != 0)
		return 1;

	printf("start function: r12 %#lx, target %p\n", (unsigned long) seen, (void*) probe);
	if (seen != (uintptr_t) probe)
	{
		printf("FAIL\n");
		return 1;
	}
	printf("PASS\n");
	return 0;
}
