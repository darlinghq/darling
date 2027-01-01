/*
 * This file is part of Darling.
 * Copyright (C) 2021 Darling developers
 *
 * Originally part of the Darling Mach Linux Kernel Module
 * Copyright (C) 2017 Lubos Dolezel
 * 
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA.
 */

#include <stddef.h>
#include <string.h>
#include <unistd.h>
#include <stdlib.h>
#include <stdio.h>
#include <errno.h>
#include <sys/mman.h>
#include "loader.h"
#include <darling-config.h>
#include "elfcalls/elfcalls.h"
#if defined(GEN_64BIT) && DARLING_EMU_GUEST_X86_64
#include "emu/emu_bridge.h"
#endif
#if defined(GEN_64BIT) && DARLING_EMU_GUEST_ARM64
#include "emu/arm64/emu_arm64.h"
#endif
#if defined(GEN_32BIT) && DARLING_EMU_GUEST32
#include "emu/emu_elfcalls32.h"
#endif

#if defined(GEN_64BIT)
#define FUNCTION_NAME setup_stack64
#define user_long_t unsigned long
#elif defined(GEN_32BIT)
#define FUNCTION_NAME setup_stack32
#define user_long_t unsigned int
#else
#error See above
#endif

#define __user

#define EXECUTABLE_PATH "executable_path="
#define EXECUTABLE_CDHASH "executable_cdhash="
#define EXECUTABLE_BOOTHASH "executable_boothash="

#if defined(GEN_32BIT) && DARLING_EMU_GUEST_PPC
// the words of a PowerPC guest's stack are big-endian
#define __put_user(value, pointer) ({ \
		__typeof__(value) _tmpval = (value); \
		if (lr->cputype == CPU_TYPE_POWERPC) \
			_tmpval = __builtin_bswap32(_tmpval); \
		memcpy((pointer), &_tmpval, sizeof(_tmpval)); \
		0; \
	})
#else
#define __put_user(value, pointer) ({ \
		__typeof__(value) _tmpval = (value); \
		memcpy((pointer), &_tmpval, sizeof(_tmpval)); \
		0; \
	})
#endif

void elfcalls_make(struct elf_calls* calls);

#if defined(__aarch64__) && defined(GEN_64BIT)
#define MLDR_ARM64_APPLEP
#endif

#if defined(GEN_64BIT) && DARLING_EMU_GUEST_ARM64
#define MLDR_EMULATED_ARM64_APPLEP
#endif

#if defined(MLDR_ARM64_APPLEP) || defined(MLDR_EMULATED_ARM64_APPLEP)
// Size in bytes of the elf_calls table so consumers can bounds-check slots.
#define MLDR_TSD_SLOT_KEY "darling_tsd_slot_offset="
#define MLDR_TSD_SLOT_SIZE (sizeof(MLDR_TSD_SLOT_KEY) + 2 * sizeof(unsigned long))
#define MLDR_ELFCALLS_SIZE_KEY "elf_calls_size="
#define MLDR_ELFCALLS_SIZE_SIZE (sizeof(MLDR_ELFCALLS_SIZE_KEY) + 2 * sizeof(size_t))
// Present, set to 1, when the PAC keys are off for this process (mldr turned
// them off, or the emulated CPU has them off), the same key name XNU's kernel
// uses for dyld.
#define MLDR_PTRAUTH_KEY "ptrauth_disabled=1"
#define MLDR_PTRAUTH_SIZE sizeof(MLDR_PTRAUTH_KEY)
#else
#define MLDR_TSD_SLOT_SIZE 0
#define MLDR_ELFCALLS_SIZE_SIZE 0
#define MLDR_PTRAUTH_SIZE 0
#endif

#ifdef MLDR_ARM64_APPLEP
// Thread-pointer-relative offset (64-bit two's complement, in hex) of the
// native rseq cpu_id_start field, which holds the CPU number; absent when the
// C library has no registered rseq area. dyld uses it for the CPU number reads
// of a macOS shared cache.
#define MLDR_RSEQ_CPU_KEY "darling_rseq_cpu_offset="
#define MLDR_APPLEP_COUNT 8
#define MLDR_RSEQ_CPU_SIZE (sizeof(MLDR_RSEQ_CPU_KEY) + 2 * sizeof(unsigned long))
uintptr_t __darling_arm64_tsd_slot_offset(void);
bool __darling_arm64_rseq_cpu_offset(intptr_t* offset);
#else
#if defined(MLDR_EMULATED_ARM64_APPLEP)
// An emulated thread's CPU number is in its thread pointer page
// (EMU_ARM64_RSEQ_CPU_OFFSET), so the guest reads it without a system call.
#define MLDR_RSEQ_CPU_KEY "darling_rseq_cpu_offset="
#define MLDR_RSEQ_CPU_SIZE (sizeof(MLDR_RSEQ_CPU_KEY) + 2 * sizeof(unsigned long))
#define MLDR_APPLEP_COUNT 8
#else
#define MLDR_APPLEP_COUNT 4
#define MLDR_RSEQ_CPU_SIZE 0
#endif
#endif

#if defined(GEN_64BIT)
// libmalloc puts allocations of up to 256 bytes into its nano zone when the kernel passes this string (XNU does for a
// process spawned with _POSIX_SPAWN_NANO_ALLOCATOR; the environment variable MallocNanoZone still overrides it). 64-bit
// macOS enables the nano zone for apps, and arm64 macOS for command-line programs too, so every 64-bit process gets it.
// 32-bit libmalloc has no nano zone.
// The zone has a fixed place, which libmalloc's NANOZONE_BASE_REGION_ADDRESS gives. An arm64 kernel with a 39-bit user
// address space (the Raspberry Pi 3 and many phones) has no such address. The string is left out there, or libmalloc
// would try, fail and say so at the start of every program.
#ifndef MLDR_NANO_BASE
#define MLDR_NANO_BASE 0x600000000000UL
#endif
#define MLDR_NANO_KEY "MallocNanoZone=1"
#define MLDR_NANO_SIZE sizeof(MLDR_NANO_KEY)
#define MLDR_NANO_COUNT 1
#else
#define MLDR_NANO_SIZE 0
#define MLDR_NANO_COUNT 0
#endif

static struct elf_calls _elfcalls;

// (this file is included once per word size)
#ifndef MLDR_STACK_STRING_HELPERS
#define MLDR_STACK_STRING_HELPERS
// The strings argv and envp point to belong to mldr's own (Linux) process: they are on the host's stack or heap, outside
// the guest's memory map. A 32-bit guest cannot even reach them (the host's stack is above 4 GiB). A 64-bit guest can,
// but nothing keeps the guest from mapping over them: the Darwin address space layout has fixed addresses (the shared
// region of a simulator, for one), and a mapping there replaces the strings the process was started with. XNU copies
// the strings onto the new process's stack, and so does this.
//
// This copies them to `dst`, in guest memory, and makes the first `count` entries of `vec` (stopping at a NULL one) point
// to the copies. Returns the number of bytes used, which is the size `dst` must have had.
static size_t relocate_strings_to_guest(char** vec, size_t count, char* dst)
{
	size_t used = 0;
	for (size_t i = 0; i < count && vec[i]; i++)
	{
		const size_t len = strlen(vec[i]) + 1;
		memcpy(dst + used, vec[i], len);
		vec[i] = dst + used;
		used += len;
	}
	return used;
}

static size_t strings_size(char* const* vec, size_t count)
{
	size_t size = 0;
	for (size_t i = 0; i < count && vec[i]; i++)
		size += strlen(vec[i]) + 1;
	return size;
}

#endif // MLDR_STACK_STRING_HELPERS

#if defined(GEN_64BIT)
// Whether the host kernel's user address space reaches as far as this page. A page that is taken counts as there.
static bool host_has_address(uintptr_t address)
{
	const size_t size = (size_t)sysconf(_SC_PAGESIZE);
	void* page = mmap((void*)address, size, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE | MAP_FIXED_NOREPLACE, -1, 0);
	if (page == MAP_FAILED)
		return errno == EEXIST;
	munmap(page, size);
	return page == (void*)address;
}
#endif

void FUNCTION_NAME(const char* filepath, struct load_results* lr)
{
	int err = 0;
	// unsigned char rand_bytes[16];
	char *executable_path;
	static char executable_buf[4096];
	user_long_t __user* argv;
	user_long_t __user* envp;
	user_long_t __user* applep;
	user_long_t __user* sp;
	char __user* exepath_user;
	size_t exepath_len;
	char __user* kernfd_user;
	char kernfd[12];
	char __user* elfcalls_user;
	char elfcalls[27];
#ifdef MLDR_EMULATED_ARM64_APPLEP
	char* emulated_elfcalls_size_user = NULL;
	char* emulated_tsd_slot_user = NULL;
	char* emulated_rseq_cpu_user = NULL;
	char* emulated_ptrauth_user = NULL;
#endif
#ifdef MLDR_ARM64_APPLEP
	char __user* tsd_slot_user;
	char tsd_slot[MLDR_TSD_SLOT_SIZE] = {0};
	char __user* elfcalls_size_user;
	char elfcalls_size[MLDR_ELFCALLS_SIZE_SIZE] = {0};
	char __user* rseq_cpu_user = NULL;
	char rseq_cpu[MLDR_RSEQ_CPU_SIZE] = {0};
	intptr_t rseq_cpu_offset = 0;
	char __user* ptrauth_user = NULL;
#endif
	const bool executable_hashes = lr->executable_cdhash[0] != '\0';
	const size_t cdhash_size = sizeof(EXECUTABLE_CDHASH) - 1 + sizeof(lr->executable_cdhash);
	const size_t boothash_size = sizeof(EXECUTABLE_BOOTHASH) - 1 + sizeof(lr->executable_boothash);
	const size_t applep_count = MLDR_APPLEP_COUNT + MLDR_NANO_COUNT + (executable_hashes ? 2 : 0);
	size_t applep_index = 0;
	char __user* applep_contents[MLDR_APPLEP_COUNT + MLDR_NANO_COUNT + 2] = {0};

#define user_long_count(_val) (((_val) + (sizeof(user_long_t) - 1)) / sizeof(user_long_t))

	elfcalls_make(&_elfcalls);

	{
		// the strings go right below the stack top, and everything else below them
		const size_t arg_size = strings_size(lr->argv, lr->argc);
		const size_t env_size = strings_size(lr->envp, lr->envc);
		// they must leave most of the stack to the program (and must not run below the mapping)
		if (arg_size + env_size > lr->stack_map_size / 4)
		{
#if defined(GEN_32BIT) && DARLING_EMU_GUEST32
			fprintf(stderr, "The argument and environment strings (%zu bytes) do not fit the main stack (%lu bytes)\n",
				arg_size + env_size, lr->stack_map_size);
			exit(1);
#endif
			// elsewhere the program can still reach the strings where they are
		}
		else
		{
			const unsigned long new_top = (lr->stack_top - arg_size - env_size) & ~15UL;
			char* const dst = (char*) new_top;
			const size_t used = relocate_strings_to_guest(lr->argv, lr->argc, dst);
			relocate_strings_to_guest(lr->envp, lr->envc, dst + used);
			lr->stack_top = new_top;
		}
	}

	// Produce executable_path=... for applep
	executable_buf[sizeof(executable_buf) - 1] = '\0';
	strncpy(executable_buf, filepath, 4096);
	if (executable_buf[sizeof(executable_buf) - 1] != '\0')
	{
		fprintf(stderr, "File path was too big\n");
		exit(1);
	}

	executable_path = executable_buf;

	if (lr->root_path)
	{
		exepath_len = strlen(executable_path);

		if (strncmp(executable_path, lr->root_path, lr->root_path_length) == 0)
		{
			memmove(executable_buf, executable_path + lr->root_path_length, exepath_len - lr->root_path_length + 1);
		}
		else
		{
			if (exepath_len + sizeof(SYSTEM_ROOT) > sizeof(executable_buf))
			{
				fprintf(stderr, "File path was too big\n");
				exit(1);
			}
			memmove(executable_buf + sizeof(SYSTEM_ROOT) - 1, executable_path, exepath_len + 1);
			memcpy(executable_buf, SYSTEM_ROOT, sizeof(SYSTEM_ROOT) - 1);
		}
		executable_path = executable_buf;
	}

	// printk(KERN_NOTICE "Stack top: %p\n", bprm->p);
	exepath_len = strlen(executable_path);
	sp = (user_long_t*) (lr->stack_top & ~(sizeof(user_long_t)-1));

	// 1 pointer for the mach header
	// 1 user_long_t for the argument count
	// `argc`-count pointers for arguments (+1 for NULL)
	// `envc`-count pointers for env vars (+1 for NULL)
	// applep_count pointers for applep arguments (already includes NULL)
	const size_t optional_string_size = MLDR_TSD_SLOT_SIZE + MLDR_ELFCALLS_SIZE_SIZE + MLDR_RSEQ_CPU_SIZE + MLDR_PTRAUTH_SIZE +
		MLDR_NANO_SIZE;
	sp -= 1 + 1 + (lr->argc + 1) + (lr->envc + 1) + MLDR_APPLEP_COUNT + MLDR_NANO_COUNT +
		user_long_count(exepath_len + sizeof(EXECUTABLE_PATH) + sizeof(kernfd) + sizeof(elfcalls) +
			optional_string_size);
	if (executable_hashes) {
		// Preserve the entry stack's alignment when adding the pointers and strings.
		const size_t hash_space = 2 * sizeof(user_long_t) + cdhash_size + boothash_size;
		sp -= user_long_count((hash_space + 15) & ~(size_t)15);
	}

	exepath_user = (char __user*) lr->stack_top - exepath_len - sizeof(EXECUTABLE_PATH);
	memcpy(exepath_user, EXECUTABLE_PATH, sizeof(EXECUTABLE_PATH)-1);
	memcpy(exepath_user + sizeof(EXECUTABLE_PATH)-1, executable_path, exepath_len + 1);

	snprintf(kernfd, sizeof(kernfd), "kernfd=%d", lr->kernfd);
	kernfd_user = exepath_user - sizeof(kernfd);
	memcpy(kernfd_user, kernfd, sizeof(kernfd));

	unsigned long elfcalls_value;
#if defined(GEN_32BIT) && DARLING_EMU_GUEST32
	// _elfcalls holds 64-bit host function pointers, which a 32-bit guest cannot call: the guest gets a table of
	// 32-bit pointers to guest stubs that reach the same functions (emu_elfcalls32.h).
	if (lr->cputype == CPU_TYPE_POWERPC)
		elfcalls_value = emu_elfcalls32_ppc_table(&_elfcalls);
	else
		elfcalls_value = emu_elfcalls32_table(&_elfcalls);
#else
	const struct elf_calls* target_elfcalls = &_elfcalls;
#if defined(GEN_64BIT) && DARLING_EMU_GUEST_X86_64
	if (lr->emulated_x86_64)
		target_elfcalls = emu_elfcalls_get_trampoline_table(&_elfcalls);
#endif
	#if defined(GEN_64BIT) && DARLING_EMU_GUEST_ARM64
	if (lr->emulated_arm64) {
		const uintptr_t arm64_elfcalls = emu_arm64_elfcalls(&_elfcalls);
		elfcalls_value = lr->has_dylinker ? arm64_elfcalls : 0;
	} else
#endif
		elfcalls_value = (unsigned long)(uintptr_t)target_elfcalls;
#endif
	snprintf(elfcalls, sizeof(elfcalls), "elf_calls=%lx", elfcalls_value);
	elfcalls_user = kernfd_user - sizeof(elfcalls);
	memcpy(elfcalls_user, elfcalls, sizeof(elfcalls));
#ifdef MLDR_EMULATED_ARM64_APPLEP
	if (lr->emulated_arm64 && lr->has_dylinker) {
		emulated_elfcalls_size_user = elfcalls_user - MLDR_ELFCALLS_SIZE_SIZE;
		snprintf(emulated_elfcalls_size_user, MLDR_ELFCALLS_SIZE_SIZE, MLDR_ELFCALLS_SIZE_KEY "%zx",
			sizeof(struct arm64_elf_calls));
		emulated_tsd_slot_user = emulated_elfcalls_size_user - MLDR_TSD_SLOT_SIZE;
		snprintf(emulated_tsd_slot_user, MLDR_TSD_SLOT_SIZE, MLDR_TSD_SLOT_KEY "%lx", EMU_ARM64_TSD_SLOT_OFFSET);
		emulated_rseq_cpu_user = emulated_tsd_slot_user - MLDR_RSEQ_CPU_SIZE;
		snprintf(emulated_rseq_cpu_user, MLDR_RSEQ_CPU_SIZE, MLDR_RSEQ_CPU_KEY "%lx", EMU_ARM64_RSEQ_CPU_OFFSET);
		if (lr->ptrauth_disabled) {
			emulated_ptrauth_user = emulated_rseq_cpu_user - MLDR_PTRAUTH_SIZE;
			memcpy(emulated_ptrauth_user, MLDR_PTRAUTH_KEY, MLDR_PTRAUTH_SIZE);
		}
	}
#endif

#ifdef MLDR_ARM64_APPLEP
	snprintf(tsd_slot, sizeof(tsd_slot), MLDR_TSD_SLOT_KEY "%lx",
	         (unsigned long)__darling_arm64_tsd_slot_offset());
	tsd_slot_user = elfcalls_user - MLDR_TSD_SLOT_SIZE;
	memcpy(tsd_slot_user, tsd_slot, MLDR_TSD_SLOT_SIZE);

	snprintf(elfcalls_size, sizeof(elfcalls_size), MLDR_ELFCALLS_SIZE_KEY "%zx", sizeof(_elfcalls));
	elfcalls_size_user = tsd_slot_user - MLDR_ELFCALLS_SIZE_SIZE;
	memcpy(elfcalls_size_user, elfcalls_size, MLDR_ELFCALLS_SIZE_SIZE);

	if (__darling_arm64_rseq_cpu_offset(&rseq_cpu_offset))
	{
		snprintf(rseq_cpu, sizeof(rseq_cpu), MLDR_RSEQ_CPU_KEY "%lx", (unsigned long)rseq_cpu_offset);
		rseq_cpu_user = elfcalls_size_user - MLDR_RSEQ_CPU_SIZE;
		memcpy(rseq_cpu_user, rseq_cpu, MLDR_RSEQ_CPU_SIZE);
	}

	if (lr->ptrauth_disabled)
	{
		ptrauth_user = elfcalls_size_user - MLDR_RSEQ_CPU_SIZE - MLDR_PTRAUTH_SIZE;
		memcpy(ptrauth_user, MLDR_PTRAUTH_KEY, MLDR_PTRAUTH_SIZE);
	}
#endif

	applep_contents[applep_index++] = exepath_user;
	applep_contents[applep_index++] = kernfd_user;
	applep_contents[applep_index++] = elfcalls_user;
	// Pack optional entries because a null pointer ends the vector.
#ifdef MLDR_ARM64_APPLEP
	applep_contents[applep_index++] = tsd_slot_user;
	applep_contents[applep_index++] = elfcalls_size_user;
	if (rseq_cpu_user)
		applep_contents[applep_index++] = rseq_cpu_user;
	if (ptrauth_user)
		applep_contents[applep_index++] = ptrauth_user;
#elif defined(MLDR_EMULATED_ARM64_APPLEP)
	if (emulated_elfcalls_size_user) {
		applep_contents[applep_index++] = emulated_elfcalls_size_user;
		applep_contents[applep_index++] = emulated_tsd_slot_user;
		applep_contents[applep_index++] = emulated_rseq_cpu_user;
		if (emulated_ptrauth_user)
			applep_contents[applep_index++] = emulated_ptrauth_user;
	}
#endif
#if defined(GEN_64BIT)
	// below the other optional strings
	if (host_has_address(MLDR_NANO_BASE)) {
		char __user* nano_user = elfcalls_user - optional_string_size;
		memcpy(nano_user, MLDR_NANO_KEY, MLDR_NANO_SIZE);
		applep_contents[applep_index++] = nano_user;
	}
#endif
	if (executable_hashes) {
		char* cdhash_user = elfcalls_user - optional_string_size - cdhash_size;
		char* boothash_user = cdhash_user - boothash_size;
		snprintf(cdhash_user, cdhash_size, EXECUTABLE_CDHASH "%s", lr->executable_cdhash);
		snprintf(boothash_user, boothash_size, EXECUTABLE_BOOTHASH "%s", lr->executable_boothash);
		applep_contents[applep_index++] = cdhash_user;
		applep_contents[applep_index++] = boothash_user;
	}

	if (lr->emulated_arm64)
		sp = (user_long_t*)((uintptr_t)sp & ~(uintptr_t)15);
	lr->stack_top = (unsigned long) sp;

	// XNU bsd/kern/kern_exec.c pushes the Mach header only if it loaded
	// a dynamic linker. Static ARM64 starts at argc.
	if ((!lr->emulated_arm64 || lr->has_dylinker) && __put_user((user_long_t) lr->mh, sp++))
	{
		fprintf(stderr, "Failed to copy mach header address to stack\n");
		exit(1);
	}
	if (__put_user((user_long_t) lr->argc, sp++))
	{
		fprintf(stderr, "Failed to copy argument count to stack\n");
		exit(1);
	}

	// Fill in argv pointers
	argv = sp;
	for (int i = 0; i < lr->argc; ++i)
	{
		if (!lr->argv[i]) {
			lr->argc = i;
			break;
		}
		if (__put_user((user_long_t) lr->argv[i], argv++))
		{
			fprintf(stderr, "Failed to copy an argument pointer to stack\n");
			exit(1);
		}
	}
	if (__put_user((user_long_t) 0, argv++))
	{
		fprintf(stderr, "Failed to null-terminate the argument pointer array\n");
		exit(1);
	}

	// Fill in envp pointers
	envp = argv;
	for (int i = 0; i < lr->envc; ++i)
	{
		if (!lr->envp[i]) {
			lr->envc = i;
			break;
		}

		if (__put_user((user_long_t) lr->envp[i], envp++))
		{
			fprintf(stderr, "Failed to copy an environment variable pointer to stack\n");
			exit(1);
		}
	}
	if (__put_user((user_long_t) 0, envp++))
	{
		fprintf(stderr, "Failed to null-terminate the environment variable pointer array\n");
		exit(1);
	}

	applep = envp; // envp is now at the end of env pointers

	for (size_t i = 0; i < applep_count; i++)
	{
		if (__put_user((user_long_t)(unsigned long) applep_contents[i], applep++))
		{
			fprintf(stderr, "Failed to copy an applep value to stack\n");
			exit(1);
		}
	}

	// get_random_bytes(rand_bytes, sizeof(rand_bytes));

	// TODO: produce stack_guard, e.g. stack_guard=0xcdd5c48c061b00fd (must contain 00 somewhere!)
	// TODO: produce malloc_entropy, e.g. malloc_entropy=0x9536cc569d9595cf,0x831942e402da316b
	// TODO: produce main_stack?
}

#undef FUNCTION_NAME
#undef user_long_t
#undef __put_user

#undef POINTER_FORMAT
#undef MLDR_ARM64_APPLEP
#undef MLDR_EMULATED_ARM64_APPLEP
#undef MLDR_TSD_SLOT_KEY
#undef MLDR_ELFCALLS_SIZE_KEY
#undef MLDR_RSEQ_CPU_KEY
#undef MLDR_PTRAUTH_KEY
#undef MLDR_APPLEP_COUNT
#undef MLDR_TSD_SLOT_SIZE
#undef MLDR_ELFCALLS_SIZE_SIZE
#undef MLDR_RSEQ_CPU_SIZE
#undef MLDR_PTRAUTH_SIZE
#undef MLDR_NANO_KEY
#undef MLDR_NANO_SIZE
#undef MLDR_NANO_COUNT
#undef MLDR_NANO_BASE
