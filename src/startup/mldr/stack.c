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
#include "loader.h"
#include <darling-config.h>
#include "elfcalls/elfcalls.h"
#if defined(__aarch64__) && defined(GEN_64BIT)
#include "fex/fex_bridge.h"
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

#define __put_user(value, pointer) ({ \
		__typeof__(value) _tmpval = (value); \
		memcpy((pointer), &_tmpval, sizeof(_tmpval)); \
		0; \
	})

void elfcalls_make(struct elf_calls* calls);

#if defined(__aarch64__)
// Private applep key naming the thread-pointer-relative offset of the ELF TLS
// slot that holds the Darwin TSD base (see elfcalls/threads.c). Only ARM64
// reads the base through a register that Linux owns, so only ARM64 advertises
// the slot and the other architectures' apple vectors are unchanged.
#define MLDR_TSD_SLOT_KEY "darling_tsd_slot_offset="
// Size in bytes of the elf_calls table, so that a consumer built against a
// longer table does not use members this loader does not have.
#define MLDR_ELFCALLS_SIZE_KEY "elf_calls_size="
// Thread-pointer-relative offset (64-bit two's complement, in hex) of the
// native rseq cpu_id_start field, which holds the CPU number; absent when the
// C library has no registered rseq area. dyld uses it for the CPU number reads
// of a macOS shared cache.
#define MLDR_RSEQ_CPU_KEY "darling_rseq_cpu_offset="
// Present, set to 1, when mldr turned the PAC keys off for this process, the
// same key name XNU's kernel uses for dyld.
#define MLDR_PTRAUTH_KEY "ptrauth_disabled=1"
#define MLDR_APPLEP_COUNT 8
#define MLDR_TSD_SLOT_SIZE (sizeof(MLDR_TSD_SLOT_KEY) + 2 * sizeof(unsigned long))
#define MLDR_ELFCALLS_SIZE_SIZE (sizeof(MLDR_ELFCALLS_SIZE_KEY) + 2 * sizeof(size_t))
#define MLDR_RSEQ_CPU_SIZE (sizeof(MLDR_RSEQ_CPU_KEY) + 2 * sizeof(unsigned long))
#define MLDR_PTRAUTH_SIZE sizeof(MLDR_PTRAUTH_KEY)
uintptr_t __darling_arm64_tsd_slot_offset(void);
bool __darling_arm64_rseq_cpu_offset(intptr_t* offset);
#else
#define MLDR_APPLEP_COUNT 4
#define MLDR_TSD_SLOT_SIZE 0
#define MLDR_ELFCALLS_SIZE_SIZE 0
#define MLDR_RSEQ_CPU_SIZE 0
#define MLDR_PTRAUTH_SIZE 0
#endif

static struct elf_calls _elfcalls;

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
#if defined(__aarch64__)
	char __user* tsd_slot_user;
	char tsd_slot[MLDR_TSD_SLOT_SIZE] = {0};
	char __user* elfcalls_size_user;
	char elfcalls_size[MLDR_ELFCALLS_SIZE_SIZE] = {0};
	char __user* rseq_cpu_user = NULL;
	char rseq_cpu[MLDR_RSEQ_CPU_SIZE] = {0};
	intptr_t rseq_cpu_offset = 0;
	char __user* ptrauth_user = NULL;
	size_t applep_index;
#endif
	char __user* applep_contents[MLDR_APPLEP_COUNT];

#define user_long_count(_val) (((_val) + (sizeof(user_long_t) - 1)) / sizeof(user_long_t))

	elfcalls_make(&_elfcalls);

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
	// `sizeof(applep_contents) / sizeof(*applep_contents)`-count pointers for applep arguments (already includes NULL)
	// space for exepath, kernfd, and elfcalls
	sp -= 1 + 1 + (lr->argc + 1) + (lr->envc + 1) + (sizeof(applep_contents) / sizeof(*applep_contents)) + user_long_count(exepath_len + sizeof(EXECUTABLE_PATH) + sizeof(kernfd) + sizeof(elfcalls) + MLDR_TSD_SLOT_SIZE + MLDR_ELFCALLS_SIZE_SIZE + MLDR_RSEQ_CPU_SIZE + MLDR_PTRAUTH_SIZE);

	exepath_user = (char __user*) lr->stack_top - exepath_len - sizeof(EXECUTABLE_PATH);
	memcpy(exepath_user, EXECUTABLE_PATH, sizeof(EXECUTABLE_PATH)-1);
	memcpy(exepath_user + sizeof(EXECUTABLE_PATH)-1, executable_path, exepath_len + 1);

	snprintf(kernfd, sizeof(kernfd), "kernfd=%d", lr->kernfd);
	kernfd_user = exepath_user - sizeof(kernfd);
	memcpy(kernfd_user, kernfd, sizeof(kernfd));

	const struct elf_calls* target_elfcalls = &_elfcalls;
#if defined(__aarch64__) && defined(GEN_64BIT)
	if (lr->emulated_x86_64)
		target_elfcalls = fex_elfcalls_get_trampoline_table(&_elfcalls);
#endif
	snprintf(elfcalls, sizeof(elfcalls), "elf_calls=%lx", (unsigned long)(uintptr_t)target_elfcalls);
	elfcalls_user = kernfd_user - sizeof(elfcalls);
	memcpy(elfcalls_user, elfcalls, sizeof(elfcalls));

#if defined(__aarch64__)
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

	applep_contents[0] = exepath_user;
	applep_contents[1] = kernfd_user;
	applep_contents[2] = elfcalls_user;
#if defined(__aarch64__)
	applep_contents[3] = tsd_slot_user;
	applep_contents[4] = elfcalls_size_user;
	// the optional entries are packed, since a NULL ends the vector
	applep_index = 5;
	if (rseq_cpu_user)
		applep_contents[applep_index++] = rseq_cpu_user;
	if (ptrauth_user)
		applep_contents[applep_index++] = ptrauth_user;
	applep_contents[applep_index] = NULL;
#else
	applep_contents[3] = NULL;
#endif

	lr->stack_top = (unsigned long) sp;

	// XXX: skip this for static executables, but we don't support them anyway...
	if (__put_user((user_long_t) lr->mh, sp++))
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

	for (int i = 0; i < sizeof(applep_contents)/sizeof(applep_contents[0]); i++)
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
