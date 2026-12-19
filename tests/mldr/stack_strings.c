/*
 * This file is part of Darling.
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

// Host-side test of where mldr puts the argument and environment strings of a
// 64-bit process (stack.c). XNU copies them onto the new process's stack; the
// strings mldr starts with are in its own Linux process, outside the guest's
// memory, where a fixed-address mapping of the guest (a simulator's shared
// cache, for one) can replace them. It checks that:
// - argv[] and envp[] on the initial stack point to copies of the strings that
//   lie inside the stack mapping, with the original contents, in order;
// - the vector layout (argc, NULL after argv and after envp, the apple vector
//   behind it) is still what dyld expects;
// - strings too large for the stack mapping are left where they were, and the
//   process still gets valid pointers.
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include "loader.h"

#define GEN_64BIT
#include "stack.c"

void elfcalls_make(struct elf_calls* calls)
{
	memset(calls, 0, sizeof(*calls));
}

uintptr_t __darling_arm64_tsd_slot_offset(void)
{
	return 0x10;
}

bool __darling_arm64_rseq_cpu_offset(intptr_t* offset)
{
	(void)offset;
	return false;
}

#if DARLING_EMU_GUEST_X86_64
struct elf_calls* emu_elfcalls_get_trampoline_table(const struct elf_calls* host_calls)
{
	return (struct elf_calls*) host_calls;
}
#endif

#if DARLING_EMU_GUEST_ARM64
uintptr_t emu_arm64_elfcalls(const struct elf_calls* host_calls)
{
	(void)host_calls;
	abort(); // This fixture builds a native stack.
}
#endif

static int failures;

static void check(bool ok, const char* what)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	if (!ok)
		failures++;
}

static bool inside(const void* pointer, const void* base, size_t size)
{
	const uintptr_t p = (uintptr_t) pointer, b = (uintptr_t) base;
	return p >= b && p < b + size;
}

static const char* const k_argv[] = { "prog", "first argument", "-x", NULL };
static const char* const k_envp[] = { "A=B", "DYLD_ROOT_PATH=/some/root", "EMPTY=", "LAST=value", NULL };

// Runs setup_stack64() on a fresh stack mapping of `stack_size` bytes that the
// loader claims to have mapped as `map_size`, and checks the result.
static void run(const char* label, size_t map_size, bool expect_relocated)
{
	// the loader owns writable copies of the pointer vectors
	char* argv[sizeof(k_argv) / sizeof(k_argv[0])];
	char* envp[sizeof(k_envp) / sizeof(k_envp[0])];
	char* orig_argv[sizeof(argv) / sizeof(argv[0])];
	char* orig_envp[sizeof(envp) / sizeof(envp[0])];
	const size_t stack_size = 1 << 20;
	void* base = mmap(NULL, stack_size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	struct load_results lr = {0};
	char what[160];

	if (base == MAP_FAILED)
	{
		perror("mmap");
		exit(1);
	}
	for (size_t i = 0; i < sizeof(argv) / sizeof(argv[0]); ++i)
		orig_argv[i] = argv[i] = (char*) k_argv[i];
	for (size_t i = 0; i < sizeof(envp) / sizeof(envp[0]); ++i)
		orig_envp[i] = envp[i] = (char*) k_envp[i];

	memset(base, 0xAA, stack_size);
	lr.mh = 0x100000000;
	lr.stack_top = (unsigned long) base + stack_size;
	lr.stack_map_size = map_size;
	lr.argc = 3;
	lr.argv = argv;
	lr.envc = 4;
	lr.envp = envp;
	lr.kernfd = 3;

	setup_stack64("/bin/prog", &lr);

	unsigned long* sp = (unsigned long*) lr.stack_top;
	snprintf(what, sizeof(what), "%s: the stack pointer is inside the stack", label);
	check(inside(sp, base, stack_size), what);
	snprintf(what, sizeof(what), "%s: argc is 3", label);
	check(sp[1] == 3, what);

	char** out_argv = (char**) &sp[2];
	char** out_envp = out_argv + 3 + 1;
	char** out_apple = out_envp + 4 + 1;
	snprintf(what, sizeof(what), "%s: argv and envp are NULL-terminated", label);
	check(out_argv[3] == NULL && out_envp[4] == NULL, what);

	bool contents = true, moved = true, kept = true;
	for (size_t i = 0; i < 3; ++i)
	{
		contents = contents && strcmp(out_argv[i], k_argv[i]) == 0;
		moved = moved && inside(out_argv[i], base, stack_size);
		kept = kept && out_argv[i] == orig_argv[i];
	}
	for (size_t i = 0; i < 4; ++i)
	{
		contents = contents && strcmp(out_envp[i], k_envp[i]) == 0;
		moved = moved && inside(out_envp[i], base, stack_size);
		kept = kept && out_envp[i] == orig_envp[i];
	}
	snprintf(what, sizeof(what), "%s: argv and envp strings have their contents", label);
	check(contents, what);
	if (expect_relocated)
	{
		snprintf(what, sizeof(what), "%s: argv and envp strings are inside the stack mapping", label);
		check(moved, what);
	}
	else
	{
		snprintf(what, sizeof(what), "%s: argv and envp strings are left where they were", label);
		check(kept, what);
	}

	bool apple_ok = out_apple[0] != NULL && strncmp(out_apple[0], "executable_path=", 16) == 0;
	size_t count = 0;
	while (out_apple[count] != NULL && count < 16)
	{
		apple_ok = apple_ok && inside(out_apple[count], base, stack_size);
		++count;
	}
	snprintf(what, sizeof(what), "%s: the apple vector starts with executable_path, is terminated and is on the stack", label);
	check(apple_ok && count > 0 && count < 16, what);

	munmap(base, stack_size);
}

int main(void)
{
	run("stack mapping large enough", 8u << 20, true);
	run("stack mapping too small for the strings", 64, false);
	return failures ? 1 : 0;
}
