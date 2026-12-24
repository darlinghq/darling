/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef DARLING_EMU_ARM64_BACKEND_H
#define DARLING_EMU_ARM64_BACKEND_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define DARLING_EMU_ARM64_ABI_VERSION 8

struct darling_emu_arm64;
struct darling_emu_arm64_process;

struct darling_emu_arm64_state {
	uint64_t x[31];
	uint64_t sp;
	uint64_t pc;
	uint64_t v[32][2];
	uint64_t tpidr;
	uint64_t tpidrro;
	uint32_t pstate;
	uint32_t fpcr;
	uint32_t fpsr;
};

enum darling_emu_arm64_stop {
	DARLING_EMU_ARM64_SVC,
	DARLING_EMU_ARM64_FETCH_FAULT,
	DARLING_EMU_ARM64_READ_FAULT,
	DARLING_EMU_ARM64_WRITE_FAULT,
	DARLING_EMU_ARM64_ILLEGAL,
	DARLING_EMU_ARM64_BREAKPOINT,
	DARLING_EMU_ARM64_INTERRUPTED,
};

struct darling_emu_arm64_exit {
	enum darling_emu_arm64_stop reason;
	uint32_t immediate; // SVC immediate
	uint64_t address;   // fault address or address of the trapping instruction
};

enum darling_emu_arm64_exchange {
	DARLING_EMU_ARM64_EXCHANGED,
	DARLING_EMU_ARM64_MISMATCH,
	DARLING_EMU_ARM64_EXCHANGE_FAULT,
};

// The loader supplies guest memory and enforces the requested access. In
// particular, read with execute=true must check instruction fetch permission.
struct darling_emu_arm64_memory {
	void* context;
	bool (*read)(void* context, uint64_t address, void* data, size_t size, bool execute);
	bool (*write)(void* context, uint64_t address, const void* data, size_t size);
	// On mismatch, write the value observed by the compare-exchange to expected.
	enum darling_emu_arm64_exchange (*compare_exchange)(void* context, uint64_t address,
		void* expected, const void* replacement, size_t size);
	// Nonzero: TPIDRRO_EL0 is the 64-bit word at this address, which the guest updates itself, instead of the
	// state's tpidrro. The address is a host address too, and the word stays mapped while the CPU exists.
	uint64_t tpidrro_address;
};

// Process flags.
enum {
	// Guest addresses are host addresses, and the host protections of guest memory allow no more than the guest
	// protections (except that pages the guest may only execute are readable). Loads and stores, exclusive and
	// atomic ones included, go to host memory directly. An access the host refuses, including one that races with
	// an unmap or a protection change, falls back to the memory callbacks (compare_exchange for an atomic), which
	// decide whether it faults. Instruction fetches always use the callbacks. The caller installs its SIGSEGV and
	// SIGBUS handlers before the first CPU exists and keeps them: the backend's handler runs first and passes on the
	// signals that are not its own.
	DARLING_EMU_ARM64_DIRECT_MEMORY = 1,
	// Each CPU translates guest code into a cache of its own. Without this flag, and with
	// DARLING_EMU_ARM64_DIRECT_MEMORY, all CPUs of the process share one translation cache: code is translated once
	// per process, and a new CPU costs little more than its registers. Without DARLING_EMU_ARM64_DIRECT_MEMORY the
	// caches are always private.
	DARLING_EMU_ARM64_PRIVATE_CODE = 2,
};

uint32_t darling_emu_arm64_abi_version(void);
// A process owns the reservation monitor and the shared translation cache (or,
// when caches are private, the list of CPU translation caches).
// code_cache_size is the size of each translation cache in bytes, 0 for the
// default. Destroy its CPUs before destroying the process.
struct darling_emu_arm64_process* darling_emu_arm64_create_process(size_t cpu_limit, uint32_t flags,
	size_t code_cache_size);
void darling_emu_arm64_destroy_process(struct darling_emu_arm64_process* process);
struct darling_emu_arm64* darling_emu_arm64_create(struct darling_emu_arm64_process* process,
	const struct darling_emu_arm64_memory* memory);
void darling_emu_arm64_destroy(struct darling_emu_arm64* cpu);

// Ask the CPU to stop at a guest instruction boundary. This may be called
// from a host signal handler or another thread while the CPU remains alive.
void darling_emu_arm64_interrupt(struct darling_emu_arm64* cpu);

// The caller serializes fork and calls these from outside guest execution.
// Prepare drains running CPUs. Lock freezes CPU membership and caches once
// the caller has frozen guest memory. Finish resumes execution in each process.
void darling_emu_arm64_fork_prepare(struct darling_emu_arm64_process* process);
void darling_emu_arm64_fork_lock(struct darling_emu_arm64_process* process);
void darling_emu_arm64_fork_finish(struct darling_emu_arm64* survivor, bool child);

// Runs this virtual CPU to a supervisor call, exception, or interruption. On a supervisor
// call state.pc is the resume address. Calls on the same CPU are serialized by
// the caller. Invalidate translations after changing executable mappings.
// The memory callbacks of a CPU are called on the thread running it.
struct darling_emu_arm64_exit darling_emu_arm64_run(struct darling_emu_arm64* cpu,
	struct darling_emu_arm64_state* state);
void darling_emu_arm64_invalidate(struct darling_emu_arm64_process* process, uint64_t address, size_t size);

#ifdef __cplusplus
}
#endif

#endif
