/*
 * This file is part of Darling.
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

// Host-side test of the apple vector mldr puts on the initial stack of a
// 64-bit arm64 process (stack.c). It checks that:
// - "ptrauth_disabled=1" is present exactly when mldr turned the PAC keys off;
// - the optional entries ("darling_rseq_cpu_offset=" and "ptrauth_disabled=1")
//   are packed, so that the absence of the first does not hide the second
//   behind the vector's terminating NULL;
// - the vector has exactly the expected entries (6 fixed ones plus each present
//   optional one), no duplicate, and a NULL right after the last; the stack is
//   pre-filled with 0xAA so that a missing string NUL or vector NULL shows.
// For an emulated arm64 process (an x86-64 host with the arm64 guest), it checks
// that the vector names the TSD slot and the CPU number word of the thread
// pointer page, and has "ptrauth_disabled=1" for an arm64e program. Every 64-bit process, native x86-64 too, gets
// "MallocNanoZone=1", which turns libmalloc's nano zone on, unless the host's address space ends below that zone.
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

// Where the nano zone would be; the real place, or one beyond the host's address space.
#define REAL_NANO_BASE 0x600000000000UL
static uintptr_t g_nano_base = REAL_NANO_BASE;
#define MLDR_NANO_BASE g_nano_base

#define GEN_64BIT
#include "stack.c"

static bool g_have_rseq;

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
	*offset = -0x20;
	return g_have_rseq;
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
#if defined(__aarch64__)
	abort(); // This fixture builds a native ARM64 stack.
#else
	return 0x5000; // the emulated process's table
#endif
}
#endif

static int failures;

static void check(bool ok, const char* what)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	if (!ok)
		failures++;
}

static bool vector_has(char** vector, size_t count, const char* entry)
{
	for (size_t i = 0; i < count; ++i)
	{
		if (strcmp(vector[i], entry) == 0)
			return true;
	}
	return false;
}

static bool vector_has_prefix(char** vector, size_t count, const char* prefix)
{
	for (size_t i = 0; i < count; ++i)
	{
		if (strncmp(vector[i], prefix, strlen(prefix)) == 0)
			return true;
	}
	return false;
}

// Builds the initial stack and reads the apple vector back the way dyld does:
// the entries up to the first NULL after envp.
static size_t build_apple_vector(bool have_rseq, bool ptrauth_disabled, char** apple, size_t apple_max, bool* terminated,
	bool emulated)
{
	static char* argv[] = { "prog", NULL };
	static char* envp[] = { "A=B", NULL };
	const size_t stack_size = 1 << 20;
	void* base = mmap(NULL, stack_size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	struct load_results lr = {0};

	if (base == MAP_FAILED)
	{
		perror("mmap");
		exit(1);
	}

	memset(base, 0xAA, stack_size);
	g_have_rseq = have_rseq;
	lr.mh = 0x100000000;
	lr.stack_top = (unsigned long) base + stack_size;
	lr.argc = 1;
	lr.argv = argv;
	lr.envc = 1;
	lr.envp = envp;
	lr.kernfd = 3;
	lr.ptrauth_disabled = ptrauth_disabled;
#if DARLING_EMU_GUEST_ARM64
	lr.emulated_arm64 = emulated;
	lr.has_dylinker = emulated;
#else
	(void)emulated;
#endif

	setup_stack64("/bin/prog", &lr);

	unsigned long* sp = (unsigned long*) lr.stack_top;
	sp += 2;               // mach header, argc
	sp += lr.argc + 1;     // argv and its NULL
	sp += lr.envc + 1;     // envp and its NULL

	size_t count = 0;
	while (*sp != 0 && count < apple_max)
		apple[count++] = (char*) *sp++;
	*terminated = *sp == 0;
	return count;
}

// The entries every 64-bit process has, whatever else the vector holds.
static void check_common(char** apple, size_t count, const char* what)
{
	char text[128];
	snprintf(text, sizeof(text), "%s: MallocNanoZone=1 present", what);
	check(vector_has(apple, count, "MallocNanoZone=1"), text);
	snprintf(text, sizeof(text), "%s: executable_path, kernfd and elf_calls intact", what);
	check(vector_has(apple, count, "executable_path=/bin/prog") && vector_has(apple, count, "kernfd=3") &&
		vector_has_prefix(apple, count, "elf_calls="), text);
}

// A host whose address space ends below the nano zone: no such entry, and no gap where it would be.
static void check_small_address_space(void)
{
	char* apple[16];
	bool terminated;
	size_t with = build_apple_vector(true, true, apple, 16, &terminated, false);
	g_nano_base = 1UL << 62;
	size_t without = build_apple_vector(true, true, apple, 16, &terminated, false);
	g_nano_base = REAL_NANO_BASE;
	check(without == with - 1 && terminated, "no nano address: one entry fewer, NULL after the last");
	check(!vector_has_prefix(apple, without, "MallocNanoZone"), "no nano address: no MallocNanoZone");
	check(vector_has(apple, without, "executable_path=/bin/prog") && vector_has(apple, without, "kernfd=3") &&
		vector_has_prefix(apple, without, "elf_calls="), "no nano address: executable_path, kernfd and elf_calls intact");

	// An address in use is there all the same.
	char used;
	check(host_has_address((uintptr_t)&used & ~((uintptr_t)sysconf(_SC_PAGESIZE) - 1)), "a page in use counts as there");
}

int main(void)
{
	char* apple[16];
	size_t count;
	bool terminated;
	if (!host_has_address(REAL_NANO_BASE))
	{
		// The counts below are those of a host with the address.
		printf("SKIP: this host has no address for the nano zone\n");
		return 77;
	}
	check_small_address_space();
#if !defined(__aarch64__)
	// A native x86-64 process.
	count = build_apple_vector(false, false, apple, 16, &terminated, false);
	check(count == 4 && terminated, "x86-64: 4 entries, NULL after the last");
	check_common(apple, count, "x86-64");
#if DARLING_EMU_GUEST_ARM64
	// An emulated arm64 process: the TSD slot and the CPU number are in the thread pointer page the loader gives each
	// thread, so both offsets are always there.
	count = build_apple_vector(false, false, apple, 16, &terminated, true);
	char expected[64];
	check(count == 7 && terminated, "emulated arm64: 7 entries, NULL after the last");
	snprintf(expected, sizeof(expected), "darling_tsd_slot_offset=%lx", EMU_ARM64_TSD_SLOT_OFFSET);
	check(vector_has(apple, count, expected), "emulated arm64: TSD slot offset present");
	snprintf(expected, sizeof(expected), "darling_rseq_cpu_offset=%lx", EMU_ARM64_RSEQ_CPU_OFFSET);
	check(vector_has(apple, count, expected), "emulated arm64: CPU number offset present");
	check(vector_has_prefix(apple, count, "elf_calls_size="), "emulated arm64: elf_calls_size present");
	check(vector_has(apple, count, "elf_calls=5000"), "emulated arm64: the emulated elf_calls table");
	check(!vector_has_prefix(apple, count, "ptrauth_disabled"), "emulated arm64, not told: no ptrauth_disabled");
	check_common(apple, count, "emulated arm64");
	// An emulated arm64e process: the emulated CPU has the address keys off.
	count = build_apple_vector(false, true, apple, 16, &terminated, true);
	check(count == 8 && terminated, "emulated arm64e: 8 entries, NULL after the last");
	check(vector_has(apple, count, "ptrauth_disabled=1"), "emulated arm64e: ptrauth_disabled=1 present");
	check(vector_has(apple, count, expected), "emulated arm64e: CPU number offset present");
	check_common(apple, count, "emulated arm64e");
#endif
	return failures ? 1 : 0;
#else
	count = build_apple_vector(true, true, apple, 16, &terminated, false);
	check(count == 8 && terminated, "keys off, rseq present: 8 entries, NULL after the last");
	check(vector_has(apple, count, "ptrauth_disabled=1"), "keys off, rseq present: ptrauth_disabled=1 present");
	check(vector_has_prefix(apple, count, "darling_rseq_cpu_offset="), "keys off, rseq present: rseq offset present");
	check_common(apple, count, "keys off, rseq present");

	count = build_apple_vector(false, true, apple, 16, &terminated, false);
	check(count == 7 && terminated, "keys off, no rseq: 7 entries, NULL after the last");
	check(vector_has(apple, count, "ptrauth_disabled=1"), "keys off, no rseq: ptrauth_disabled=1 still present");
	check(!vector_has_prefix(apple, count, "darling_rseq_cpu_offset="), "keys off, no rseq: no rseq offset");
	check(vector_has_prefix(apple, count, "elf_calls_size="), "keys off, no rseq: fixed entries intact");
	check_common(apple, count, "keys off, no rseq");

	count = build_apple_vector(true, false, apple, 16, &terminated, false);
	check(count == 7 && terminated, "keys on, rseq present: 7 entries, NULL after the last");
	check(!vector_has_prefix(apple, count, "ptrauth_disabled"), "keys on, rseq present: no ptrauth_disabled");
	check(vector_has_prefix(apple, count, "darling_rseq_cpu_offset="), "keys on, rseq present: rseq offset present");

	count = build_apple_vector(false, false, apple, 16, &terminated, false);
	check(count == 6 && terminated, "keys on, no rseq: 6 entries, NULL after the last");
	check(!vector_has_prefix(apple, count, "ptrauth_disabled"), "keys on, no rseq: no ptrauth_disabled");
	check_common(apple, count, "keys on, no rseq");

	return failures ? 1 : 0;
#endif
}
