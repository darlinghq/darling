/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "emu_arm64.h"
#include "emu_arm64_backend.h"
#include "emu_arm64_vm.h"
#include "../../loader.h"

#include <dlfcn.h>
#include <errno.h>
#include <limits.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/sysinfo.h>
#include <unistd.h>

#define PRIVATE
#include <arm/cpu_capabilities.h>
#undef PRIVATE

#define BACKEND_LIB "libdarling-dynarmic.so"

static struct emu_arm64_vm guest_vm;

void emu_arm64_register_memory(uintptr_t start, size_t size, int prot)
{
	if (!emu_arm64_vm_register(&guest_vm, start, size, prot)) {
		fputs("mldr: invalid ARM64 guest mapping\n", stderr);
		exit(1);
	}
}

static bool read_guest(void* context, uint64_t address, void* data, size_t size, bool execute)
{
	if (!emu_arm64_vm_access(context, address, size, execute ? PROT_EXEC : PROT_READ))
		return false;
	// These are ranges mapped by the loader, with guest and host VAs equal.
	// An x86-64 executable mapping is also readable by the host CPU.
	memcpy(data, (const void*)(uintptr_t)address, size);
	return true;
}

static bool write_guest(void* context, uint64_t address, const void* data, size_t size)
{
	if (!emu_arm64_vm_access(context, address, size, PROT_WRITE))
		return false;
	memcpy((void*)(uintptr_t)address, data, size);
	return true;
}

static enum darling_emu_arm64_exchange exchange_guest(void* context, uint64_t address,
	const void* expected, const void* replacement, size_t size)
{
	if (!size || (address & (size - 1)) || !emu_arm64_vm_access(context, address, size, PROT_READ | PROT_WRITE))
		return DARLING_EMU_ARM64_EXCHANGE_FAULT;
#define EXCHANGE(type) do { \
		type old_value, new_value; \
		memcpy(&old_value, expected, sizeof(type)); \
		memcpy(&new_value, replacement, sizeof(type)); \
		return __atomic_compare_exchange_n((type*)(uintptr_t)address, &old_value, new_value, false, \
			__ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST) ? DARLING_EMU_ARM64_EXCHANGED : DARLING_EMU_ARM64_MISMATCH; \
	} while (0)
	switch (size) {
	case 1: EXCHANGE(uint8_t);
	case 2: EXCHANGE(uint16_t);
	case 4: EXCHANGE(uint32_t);
	case 8: EXCHANGE(uint64_t);
	case 16: EXCHANGE(__uint128_t);
	default: return DARLING_EMU_ARM64_EXCHANGE_FAULT;
	}
#undef EXCHANGE
}

uintptr_t emu_arm64_setup_commpage(void)
{
	const uint8_t page_shift = 14; // Darwin ARM64 ABI uses 16 KiB guest pages.
	uint8_t* const address = (void*)_COMM_PAGE64_BASE_ADDRESS;
	const size_t size = _COMM_PAGE64_AREA_LENGTH;
	uint8_t* page = mmap(address, size, PROT_READ | PROT_WRITE,
		MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
	if (page != address) {
		fputs("mldr: cannot map ARM64 commpage at its ABI address\n", stderr);
		exit(1);
	}

	// ARM64 baseline instruction set only. Host x86 feature bits do not
	// describe what the translator supports.
	const uint64_t caps = kHasNeon | kHasVfp | kHasFMA | kCache64 | kUP | (1 << kNumCPUsShift);
	const uint32_t caps32 = (uint32_t)caps;
	const uint16_t version = _COMM_PAGE_THIS_VERSION;
#define FIELD(name) (page + (_COMM_PAGE_##name - _COMM_PAGE64_BASE_ADDRESS))
	memcpy(FIELD(SIGNATURE), "commpage 64-bit", sizeof("commpage 64-bit"));
	memcpy(FIELD(VERSION), &version, sizeof(version));
	memcpy(FIELD(CPU_CAPABILITIES64), &caps, sizeof(caps));
	memcpy(FIELD(CPU_CAPABILITIES), &caps32, sizeof(caps32));
	*FIELD(ACTIVE_CPUS) = *FIELD(PHYSICAL_CPUS) = *FIELD(LOGICAL_CPUS) = 1;
	*FIELD(CACHE_LINESIZE) = 64;
	*FIELD(USER_PAGE_SHIFT_64) = *FIELD(KERNEL_PAGE_SHIFT) = page_shift;
	struct sysinfo info;
	if (sysinfo(&info) == 0) {
		const uint64_t bytes = (uint64_t)info.totalram * info.mem_unit;
		memcpy(FIELD(MEMORY_SIZE), &bytes, sizeof(bytes));
	}
#undef FIELD

	if (mprotect(page, size, PROT_READ) != 0) {
		perror("mldr: cannot protect ARM64 commpage");
		exit(1);
	}
	emu_arm64_register_memory((uintptr_t)page, size, PROT_READ);
	return (uintptr_t)page;
}

static char** copy_strings(char* const* strings, size_t count, uintptr_t* top, uintptr_t limit)
{
	char** copy = calloc(count + 1, sizeof(*copy));
	if (!copy) {
		perror("mldr: copying ARM64 guest arguments");
		exit(1);
	}
	for (size_t i = 0; i < count; ++i) {
		const size_t len = strlen(strings[i]) + 1;
		if (len > *top - limit) {
			fputs("mldr: ARM64 guest argument list exceeds its initial stack\n", stderr);
			exit(1);
		}
		*top -= len;
		copy[i] = memcpy((void*)*top, strings[i], len);
	}
	return copy;
}

void emu_arm64_copy_arguments(struct load_results* lr)
{
	const uintptr_t bottom = lr->stack_top - lr->stack_map_size;
	// Reserve space for the common stack builder's pointer and apple vectors.
	const uintptr_t vectors = (lr->argc + lr->envc) * sizeof(uintptr_t) + 2 * PATH_MAX;
	if (vectors >= lr->stack_map_size) {
		fputs("mldr: ARM64 guest argument vectors exceed its initial stack\n", stderr);
		exit(1);
	}
	const uintptr_t limit = bottom + vectors;
	lr->argv = copy_strings(lr->argv, lr->argc, &lr->stack_top, limit);
	lr->envp = copy_strings(lr->envp, lr->envc, &lr->stack_top, limit);
}

static void* open_backend(void)
{
	const char* override = getenv("DARLING_EMU_BACKEND_ARM64");
	if (override && *override)
		return dlopen(override, RTLD_LOCAL | RTLD_NOW);

	// Both installed mldr paths share the library directory, as for PPC.
	char self[PATH_MAX];
	const ssize_t len = readlink("/proc/self/exe", self, sizeof(self) - 1);
	if (len > 0) {
		self[len] = '\0';
		char* slash = strrchr(self, '/');
		if (slash) {
			*slash = '\0';
			const char* relative[] = {"../lib/" BACKEND_LIB, "../../../lib/" BACKEND_LIB};
			for (size_t i = 0; i < sizeof(relative) / sizeof(relative[0]); ++i) {
				char path[PATH_MAX];
				const int n = snprintf(path, sizeof(path), "%s/%s", self, relative[i]);
				if (n > 0 && (size_t)n < sizeof(path)) {
					void* handle = dlopen(path, RTLD_LOCAL | RTLD_NOW);
					if (handle)
						return handle;
				}
			}
		}
	}
	return dlopen(BACKEND_LIB, RTLD_LOCAL | RTLD_NOW);
}

static long linux_vm_syscall(struct darling_emu_arm64_state* state)
{
	// AArch64 Linux UAPI uses asm-generic/unistd.h. Arguments and result
	// are x0..x5 and x0 respectively, with x8 naming the call.
	const uint64_t* x = state->x;
	switch (x[8]) {
	case 215: // munmap
		return emu_arm64_vm_unmap(&guest_vm, x[0], x[1]);
	case 222: // mmap
		return emu_arm64_vm_map(&guest_vm, x[0], x[1], x[2], x[3], x[4], x[5]);
	case 226: // mprotect
		return emu_arm64_vm_protect(&guest_vm, x[0], x[1], x[2]);
	default:
		return -ENOSYS;
	}
}

struct arm64_code_cache {
	struct darling_emu_arm64* cpu;
	__typeof__(darling_emu_arm64_invalidate)* invalidate;
};

static void invalidate_code(void* context, uint64_t address, size_t size)
{
	struct arm64_code_cache* cache = context;
	cache->invalidate(cache->cpu, address, size);
}

void emu_arm64_start_main_thread(struct load_results* lr)
{
	void* backend = open_backend();
	if (!backend) {
		fprintf(stderr, "mldr: cannot open %s: %s\n", BACKEND_LIB, dlerror());
		exit(1);
	}
	__typeof__(darling_emu_arm64_abi_version)* version = dlsym(backend, "darling_emu_arm64_abi_version");
	__typeof__(darling_emu_arm64_create)* create = dlsym(backend, "darling_emu_arm64_create");
	__typeof__(darling_emu_arm64_run)* run = dlsym(backend, "darling_emu_arm64_run");
	__typeof__(darling_emu_arm64_destroy)* destroy = dlsym(backend, "darling_emu_arm64_destroy");
	__typeof__(darling_emu_arm64_invalidate)* invalidate = dlsym(backend, "darling_emu_arm64_invalidate");
	if (!version || version() != DARLING_EMU_ARM64_ABI_VERSION || !create || !run || !destroy || !invalidate) {
		fprintf(stderr, "mldr: %s needs ARM64 backend ABI %u\n", BACKEND_LIB, DARLING_EMU_ARM64_ABI_VERSION);
		exit(1);
	}

	const struct darling_emu_arm64_memory memory = {&guest_vm, read_guest, write_guest, exchange_guest};
	struct darling_emu_arm64* cpu = create(&memory);
	if (!cpu) {
		fputs("mldr: cannot create ARM64 virtual CPU\n", stderr);
		exit(1);
	}

	struct darling_emu_arm64_state state = {.pc = lr->entry_point, .sp = lr->stack_top};
	struct arm64_code_cache cache = {cpu, invalidate};
	guest_vm.context = &cache;
	guest_vm.invalidate = invalidate_code;
	struct darling_emu_arm64_exit stop;
	for (;;) {
		stop = run(cpu, &state);
		if (stop.reason != DARLING_EMU_ARM64_SVC || stop.immediate != 0)
			break;
		state.x[0] = linux_vm_syscall(&state);
	}
	destroy(cpu);
	switch (stop.reason) {
	case DARLING_EMU_ARM64_SVC:
		// ARM64 Darwin BSD trap ABI: x16 is the syscall number and x0
		// holds argument one. See XNU bsd/dev/arm/systemcalls.c and
		// bsd/kern/syscalls.master for SYS_exit (1).
		if (stop.immediate == 0x80 && state.x[16] == 1)
			_exit((int)state.x[0]);
		fprintf(stderr, "mldr: unsupported ARM64 SVC #%u, x16=%lu, x8=%lu\n",
			stop.immediate, (unsigned long)state.x[16], (unsigned long)state.x[8]);
		break;
	case DARLING_EMU_ARM64_FETCH_FAULT:
	case DARLING_EMU_ARM64_READ_FAULT:
	case DARLING_EMU_ARM64_WRITE_FAULT:
		raise(SIGSEGV);
		break;
	case DARLING_EMU_ARM64_BREAKPOINT:
		raise(SIGTRAP);
		break;
	case DARLING_EMU_ARM64_ILLEGAL:
		raise(SIGILL);
		break;
	}
	_exit(1);
}
