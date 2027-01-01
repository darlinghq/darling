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

// 11: CNTVCT_EL0 and CNTPCT_EL0 count CLOCK_MONOTONIC in mach time units (24 MHz), and CNTFRQ_EL0 says so.
// 12: translations return through the host's stack; saved ones have another format.
// 14: a state with DARLING_EMU_ARM64_PSTATE_SS runs one instruction.
// 15: breakpoint and watchpoint registers (darling_emu_arm64_set_debug_registers).
#define DARLING_EMU_ARM64_ABI_VERSION 15

struct darling_emu_arm64;
struct darling_emu_arm64_process;

// PSTATE.SS, the software step bit, at its place in SPSR_EL1: darling_emu_arm64_run runs one instruction.
#define DARLING_EMU_ARM64_PSTATE_SS (1u << 21)
// Darling's own bit, reserved in SPSR_EL1: the thread's breakpoint and watchpoint registers are armed. darlingserver sets
// it in the state a signal handler returns with (duct-tape/src/thread.c), as it does PSTATE.SS.
#define DARLING_EMU_ARM64_PSTATE_DEBUG (1u << 27)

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

// DBGBVR<n>_EL1, DBGBCR<n>_EL1, DBGWVR<n>_EL1 and DBGWCR<n>_EL1, in the layout of Darwin's ARM_DEBUG_STATE64. The enable,
// byte address select, load/store control and address mask fields are used.
#define DARLING_EMU_ARM64_DEBUG_REGISTERS 16
struct darling_emu_arm64_debug_registers {
	uint64_t bvr[DARLING_EMU_ARM64_DEBUG_REGISTERS], bcr[DARLING_EMU_ARM64_DEBUG_REGISTERS];
	uint64_t wvr[DARLING_EMU_ARM64_DEBUG_REGISTERS], wcr[DARLING_EMU_ARM64_DEBUG_REGISTERS];
};

enum darling_emu_arm64_stop {
	DARLING_EMU_ARM64_SVC,
	DARLING_EMU_ARM64_FETCH_FAULT,
	DARLING_EMU_ARM64_READ_FAULT,
	DARLING_EMU_ARM64_WRITE_FAULT,
	DARLING_EMU_ARM64_ILLEGAL,
	DARLING_EMU_ARM64_BREAKPOINT,
	DARLING_EMU_ARM64_INTERRUPTED,
	DARLING_EMU_ARM64_STEPPED, // the state had PSTATE.SS, and its instruction is done; address is the next one
	// An armed breakpoint or watchpoint: the instruction at the state's pc has not run. address is the breakpoint's, or
	// the first byte that is watched and about to be accessed.
	DARLING_EMU_ARM64_DEBUG_HIT,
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
	// Optional: a supervisor call the loader can complete without darling_emu_arm64_run returning. Called on the
	// thread running the CPU, at the SVC instruction at address with that immediate, with x0-x8 of the guest in x,
	// which it may change. Returns true when it did the call: execution goes on after the instruction. False: the CPU
	// stops for the call as usual (DARLING_EMU_ARM64_SVC), with no register changed. It must not block, run guest
	// code, or change guest mappings or signal state.
	bool (*fast_svc)(void* context, uint64_t address, uint32_t immediate, uint64_t x[9]);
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
	// With a shared translation cache: a block runs in an interpreter for its first few runs and is translated only
	// after that. Most code a program runs while it starts runs only a few times, and translating it costs much more
	// than interpreting it. Instructions the interpreter does not handle (vector and floating-point arithmetic,
	// exclusive and atomic accesses, system instructions) are always translated. Interpreted loads and stores go
	// through the memory callbacks; one that faults stops at its instruction like translated code.
	DARLING_EMU_ARM64_INTERPRET_COLD = 4,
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
// With PSTATE.SS in the state it runs one instruction at most, and the bit is gone once that is done (a supervisor
// call's stop still says SVC). After a fault or an interruption that came before the instruction, the bit is still set.
struct darling_emu_arm64_exit darling_emu_arm64_run(struct darling_emu_arm64* cpu,
	struct darling_emu_arm64_state* state);
void darling_emu_arm64_invalidate(struct darling_emu_arm64_process* process, uint64_t address, size_t size);
// Gives the CPU the breakpoints and watchpoints it stops at while the state it runs has DARLING_EMU_ARM64_PSTATE_DEBUG.
// It then runs one instruction at a time. Without the bit nothing is compared. The child of a fork has none.
void darling_emu_arm64_set_debug_registers(struct darling_emu_arm64* cpu,
	const struct darling_emu_arm64_debug_registers* registers);

// Persistent translation cache: translations of guest code mapped from files are written to a file and reused by later
// processes of the same program, so code is not translated again in every process.
//
// An executable mapping of a file, as the loader describes it. A mapping's translations are only reused for a mapping
// at the same address, of the same size, from the same offset of a file with the same inode, size and modification
// time, whose Mach-O header has the same UUID and CPU type.
struct darling_emu_arm64_image {
	uint64_t address;
	uint64_t size;
	uint8_t uuid[16];
	uint32_t cputype;
	uint32_t cpusubtype;
	uint64_t file_offset;
	uint64_t inode;
	uint64_t file_size;
	int64_t mtime_sec;
	int64_t mtime_nsec;
};

struct darling_emu_arm64_cache_stats {
	uint64_t loaded;      // blocks read from the file
	uint64_t activated;   // of them, blocks whose code was mapped again and which were used
	uint64_t translated;  // blocks translated since the file was read that could be saved
	uint64_t saved;       // bytes written by the last save
};

// Opens the cache of a program, in directory (one file per main image; the caller creates directory and makes it
// private to the user). Call it before the first CPU runs and before any image mapping is reported, with the main
// executable's image. Translations from the file are used only for images reported by darling_emu_arm64_map_image.
// Returns the number of blocks loaded (0 also when there is no usable file), or -1 when this process cannot keep a
// cache (translations not shared between its CPUs, or no build identity of the backend).
long darling_emu_arm64_cache_open(struct darling_emu_arm64_process* process, const char* directory,
	const struct darling_emu_arm64_image* main_image);
// A file was mapped executable at image->address (also before the cache is opened, or without one). Replaces
// darling_emu_arm64_invalidate for such a mapping: translations of other code in the range are dropped.
void darling_emu_arm64_map_image(struct darling_emu_arm64_process* process, const struct darling_emu_arm64_image* image);
// Writes the cache file when the process has translated enough new code since it was read or last written. CPUs may
// run meanwhile. Also called by the backend itself from time to time while a CPU runs.
void darling_emu_arm64_cache_save(struct darling_emu_arm64_process* process);
void darling_emu_arm64_cache_get_stats(struct darling_emu_arm64_process* process, struct darling_emu_arm64_cache_stats* stats);

// Ahead-of-time translations of libraries (tools/darling-aot): translations made before any process runs, one file per
// library, loaded into any process that maps that library at the address they were made for. Each library's
// translations sit at their own offset below the shared cache, at the same distance from the code they call in every
// process, so they need no relocation beyond the host addresses the files list.
//
// Opens the store of a process (directory/<backend build name>/<UUID>-<CPU type>.aot), with translations shared between
// its CPUs. Returns 0, or -1 when this process cannot use one. From then on, darling_emu_arm64_map_image loads the file
// of a library whose recorded mapping (address, file, offset) is the one reported, and its translations are used.
long darling_emu_arm64_aot_open(struct darling_emu_arm64_process* process, const char* directory);

// Shared caches (dyld's: many libraries in one file, mapped at the same address in every process). They are too big to
// translate as a whole, so the processes of a user record which blocks they translated themselves, and darling-aot
// --shared-cache translates the recorded ones for all of them.
//
// Opens directory (private to the user) for the records and the translations made from them. Needs the store
// (darling_emu_arm64_aot_open); records are written when the persistent cache is saved. Returns 0 or -1.
long darling_emu_arm64_shared_cache_open(struct darling_emu_arm64_process* process, const char* directory);
// darling_emu_arm64_map_image for the code of a shared cache: image has the UUID of the cache file's header.
void darling_emu_arm64_map_shared_cache(struct darling_emu_arm64_process* process,
	const struct darling_emu_arm64_image* image);
// The name of the record of a cache file: guest addresses (uint64_t) in the order they were first needed, with a few
// duplicates where processes wrote at the same time.
int darling_emu_arm64_shared_cache_record_name(const struct darling_emu_arm64_image* image, char* buffer, size_t size);
// Leaves a symbolic link to the cache file open as fd next to its record (<UUID>-<CPU type>.file), for darling-aot
// --update. The path is this process's; a link to a cache file that moved is replaced.
void darling_emu_arm64_shared_cache_remember_file(struct darling_emu_arm64_process* process,
	const struct darling_emu_arm64_image* image, int fd);

struct darling_emu_arm64_aot_stats {
	uint64_t regions;    // library files loaded
	uint64_t blocks;     // blocks they hold
	uint64_t activated;  // blocks made available (their library's code mapped where they were made)
	uint64_t translated; // blocks the process translated itself that could have been made ahead of time
};
void darling_emu_arm64_aot_get_stats(struct darling_emu_arm64_process* process, struct darling_emu_arm64_aot_stats* stats);

// Building the store. The name of the store's subdirectory for this backend build; < 0 without a build identity.
int darling_emu_arm64_aot_build_name(char* buffer, size_t size);
// The size of the area for the libraries' code and the byte range of the constant pool open to their constants
// (all 0: none in this process).
void darling_emu_arm64_aot_layout(struct darling_emu_arm64_process* process, uint64_t* area_size, uint64_t* pool_begin,
	uint64_t* pool_end);

struct darling_emu_arm64_aot_region {
	// In: where the library's code goes in the area, and its slice of the constant pool.
	uint64_t region_offset, region_size, pool_offset, pool_size;
	// Out: bytes of each used, blocks translated, bytes of the file written.
	uint64_t region_used, pool_used, blocks, file_size;
	// In: translate the seeds only, not what they lead to.
	uint32_t seeds_only;
	// In: continue the image's file, which was made with the same offsets: only what it does not have is translated, and
	// the file that replaces it has both.
	uint32_t extend;
};
// Translates the guest code in [code_start, code_end) reachable from seeds (guest addresses: function starts and other
// entry points) through direct branches and calls, without running it, and writes the library's file for image (the
// mapping processes will report) into directory/<build name>. The CPU's memory callbacks read the code. No CPU of the
// process may run. Returns the blocks translated (0: only with extend, when there is nothing to add; the file stays as
// it is), -1 on failure (nothing written; also when the file to extend is missing or does not fit), -2 when it was
// translated but the file could not be written (errno says why; an older file stays).
long darling_emu_arm64_aot_translate(struct darling_emu_arm64* cpu, const struct darling_emu_arm64_image* image,
	uint64_t code_start, uint64_t code_end, const uint64_t* seeds, size_t seed_count,
	struct darling_emu_arm64_aot_region* region, const char* directory);

#ifdef __cplusplus
}
#endif

#endif
