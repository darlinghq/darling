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

#ifndef _MLDR_EMU_PPC_BACKEND_H_
#define _MLDR_EMU_PPC_BACKEND_H_

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// What mldr and the PowerPC CPU backend (libdarling-ppc.so, emu/ppc/backend/) share. The backend runs 32-bit
// PowerPC code in user mode; the guest's memory is the low 4 GiB of the process (a guest address is the host
// address) unless darling_ppc_set_guest_base moved it, in big-endian byte order. Everything else is mldr's: the
// guest's system calls, its faults and the time base.
//
// The backend exports darling_ppc_abi_version, which returns this number; mldr refuses a backend with another.
// Bump it on any change below.
//
// Version 2 adds darling_ppc_invalidate and darling_ppc_protect, so that cores which translate guest code can
// follow the guest's writes to it and its page protections.
//
// Version 3 adds darling_ppc_interrupt and the interrupt callback, so that mldr can run the guest's signal handlers
// at a point where the guest's registers are in a state it can change.
//
// Version 4 adds darling_ppc_thread_id and darling_ppc_interrupt_thread, so that a host thread can ask the guest code
// that runs on another thread for the interrupt callback (mldr's tick for the vertical retrace tasks of a classic
// program, emu_ppc_tick.c).
//
// Version 5 adds darling_ppc_copy, so that mldr can read and write the guest's memory for a system call without a
// system call of its own.
//
// Version 6 adds AltiVec: the vector registers and the VSCR of a thread, and the processor model that mldr selected.
//
// Version 7 adds the native copy call (EMU_PPC_NATIVE_COPY_LEV), which the backend answers itself.
//
// Version 8 adds the native compare call (EMU_PPC_NATIVE_COMPARE_LEV), likewise.
#define EMU_PPC_BACKEND_ABI_VERSION 8U
// "sc 4": copies memory natively for the guest's memmove-like routines. r3: destination, r4: source, r5: length.
// r0 gets the number of bytes copied, at most EMU_PPC_NATIVE_COPY_PIECE; no other register changes. The bytes are the
// first ones of the range, or the last ones if the destination starts inside the source (memmove's direction), so that
// the rest is still a memmove of the remaining bytes, which the guest repeats or does itself. 0: nothing was copied
// and the guest copies itself (memory that is not there or not writable, so that the guest takes its own fault; blocks
// that overlap with a distance below EMU_PPC_NATIVE_COPY_MIN_SHIFT). The guest issues it only where the commpage says
// so (_COMM_PAGE_NATIVE_COPY_MIN).
#define EMU_PPC_NATIVE_COPY_LEV 4U
#define EMU_PPC_NATIVE_COPY_PIECE (1U << 20)
#define EMU_PPC_NATIVE_COPY_MIN_SHIFT 256U
// the shortest copy the commpage asks the guest to hand over, unless DARLING_PPC_NATIVE_COPY_MIN says otherwise
#define EMU_PPC_NATIVE_COPY_MIN_DEFAULT 64U
// "sc 5": compares memory natively. r3 and r4: the blocks, r5: length. r0 gets the number of equal bytes from the start,
// of at most EMU_PPC_NATIVE_COPY_PIECE compared, or EMU_PPC_NATIVE_COMPARE_NONE: the guest compares itself (memory that
// is not there, so that the guest takes its own fault). No other register changes. A call of its own rather than an
// operand of sc 4, with its own commpage word (_COMM_PAGE_NATIVE_COMPARE_MIN): an mldr without it leaves the word 0.
#define EMU_PPC_NATIVE_COMPARE_LEV 5U
#define EMU_PPC_NATIVE_COMPARE_NONE 0xffffffffU
#define EMU_PPC_NATIVE_COMPARE_MIN_DEFAULT 128U
#define EMU_PPC_CPU_MODEL_G3 3U
#define EMU_PPC_CPU_MODEL_G4 4U

// The registers of a guest thread, as the backend hands them to mldr and takes them back.
struct emu_ppc_cpu {
	uint32_t gpr[32];
	// the address of the next instruction to run
	uint32_t pc;
	uint32_t lr;
	uint32_t ctr;
	uint32_t cr;
	uint32_t xer;
	uint32_t fpscr;
	uint32_t vrsave;
	// what the guest reads as SPR 259 (SPRG3): the thread's TSD base
	uint32_t tsd_base;
	// the floating-point registers, as the IEEE double bits
	uint64_t fpr[32];
	// EMU_PPC_CPU_MODEL_G3 or EMU_PPC_CPU_MODEL_G4: set by mldr when it runs guest code
	uint32_t ppc_model;
	// Whether vr and vscr hold the thread's vector registers: 0 until the thread has used AltiVec, so that a program
	// without vector code does not pay for them at each system call. mldr sets it for registers it gives the thread.
	uint32_t vector_valid;
	uint32_t vscr;
	// the vector registers, each as stvx stores it
	uint8_t vr[32][16];
};

// What stopped the guest besides a system call.
enum emu_ppc_exception {
	// an illegal or privileged instruction, or a trap (tw, twi); cause: EMU_PPC_CAUSE_*
	EMU_PPC_EXCEPTION_PROGRAM = 1,
	// a misaligned access that the CPU leaves to the system (a floating-point load or store, lmw, stmw) or that cannot
	// be done (lwarx, stwcx.); address: the address accessed
	EMU_PPC_EXCEPTION_ALIGNMENT = 2,
	// an access that the backend found to be invalid (eciwx, ecowx); address: the address accessed
	EMU_PPC_EXCEPTION_DATA = 3,
};

// The cause of EMU_PPC_EXCEPTION_PROGRAM (the bits of SRR1 the architecture defines for it)
#define EMU_PPC_CAUSE_FLOATING_POINT (1U << 20)
#define EMU_PPC_CAUSE_ILLEGAL (1U << 19)
#define EMU_PPC_CAUSE_PRIVILEGED (1U << 18)
#define EMU_PPC_CAUSE_TRAP (1U << 17)

// What a callback tells the backend to do next
enum emu_ppc_next {
	EMU_PPC_CONTINUE = 0,
	// darling_ppc_run returns: the guest thread is over
	EMU_PPC_STOP = 1,
};

struct emu_ppc_host_ops {
	// An sc instruction, `inst`; cpu->pc is the instruction after it. The registers in `cpu` may be changed.
	enum emu_ppc_next (*system_call)(struct emu_ppc_cpu* cpu, uint32_t inst);
	// cpu->pc is the instruction that raised the exception; it runs again unless cpu->pc is changed.
	enum emu_ppc_next (*exception)(struct emu_ppc_cpu* cpu, enum emu_ppc_exception kind, uint32_t cause,
		uint32_t address);
	// The 64-bit time base, which mftb reads.
	uint64_t (*time_base)(void);
	// darling_ppc_interrupt was called on this thread: the guest is at a point between instructions (a block boundary
	// on the cores that translate), cpu->pc the next one, and it goes on from cpu->pc afterwards. The registers in
	// `cpu` may be changed, to run a signal handler of the guest.
	enum emu_ppc_next (*interrupt)(struct emu_ppc_cpu* cpu);
};

typedef uint32_t (*emu_ppc_abi_version_fn)(void);
// Asks the guest code that runs on the calling thread (now or at its next run) to call the interrupt callback soon. It
// only stores a flag, so it may be called from a signal handler. A thread that never ran guest code ignores it.
typedef void (*emu_ppc_interrupt_fn)(void);
// Runs a guest thread from the registers in `cpu` on the calling host thread, until a callback returns
// EMU_PPC_STOP. `cpu` then holds the thread's registers.
typedef void (*emu_ppc_run_fn)(struct emu_ppc_cpu* cpu, const struct emu_ppc_host_ops* ops);

// The number that names the calling thread to darling_ppc_interrupt_thread, or 0 if no guest code has run on it. A number is
// never given to another thread.
typedef uint64_t (*emu_ppc_thread_id_fn)(void);
// Like darling_ppc_interrupt, for the thread that darling_ppc_thread_id gave `id`, which may be another one than the
// caller. It only stores a flag; a thread that has ended, or that never ran guest code, ignores it. Not for a signal
// handler (it takes a lock).
typedef void (*emu_ppc_interrupt_thread_fn)(uint64_t id);

// The guest's code changed, or went away: [start, start + length) intersected with the guest's 4 GiB window (below 4 GiB
// when guest_base is 0, or [base, base + 2^32) after darling_ppc_set_guest_base) holds other instructions now, in every
// thread's translated code. Call it after the new code is written, and, for a page that became writable, after
// darling_ppc_protect reported that. Any thread may call it, one that never ran guest code included; the threads that
// are running pick it up at their next block boundary.
typedef void (*emu_ppc_invalidate_fn)(uint64_t start, uint64_t length);
// The protection (PROT_READ, PROT_WRITE, PROT_EXEC) the guest's pages [start, start + length) (intersected with the
// guest's 4 GiB window) have now, from an mmap, mprotect, munmap (PROT_NONE) or mremap. Pages known to be read-only
// run without a check for their code changing, because that takes an mprotect, so report every change. Any thread may
// call it.
typedef void (*emu_ppc_protect_fn)(uint64_t start, uint64_t length, int prot);

// Copies `length` bytes from `src` to `dst`, one of which is guest memory (the guest's 4 GiB window, the low 4 GiB
// unless darling_ppc_set_guest_base moved it): 0, or -EFAULT if
// the guest memory is not mapped there, or not with the access the copy needs (the bytes before the fault may have
// been copied). The backend's fault handler takes the fault, so any thread may call it, one that never ran guest
// code included; not a signal handler.
typedef int (*emu_ppc_copy_fn)(void* dst, const void* src, size_t length);

// Optional additive guest-base window hooks (the ABI version is unchanged; default base is 0, low 4 GiB).
// Sets the host base of the guest's 4 GiB window (must be 0, or page-aligned and >= 2^32 with room for the 4096-byte
// guard page at base + 2^32) before the first darling_ppc_run, darling_ppc_invalidate, or darling_ppc_protect, which
// lock it, and before the first darling_ppc_copy, which uses the base but does not lock it. When caller_owns_guard is
// nonzero, the caller owns the PROT_NONE guard page at base + 2^32. Returns 1 on success, or 0 for an invalid base or if
// already locked with a different (base, caller_owns_guard != 0).
int darling_ppc_set_guest_base(uintptr_t base, int caller_owns_guard);
uintptr_t darling_ppc_guest_base(void);

#ifdef __cplusplus
}
#endif

#endif // _MLDR_EMU_PPC_BACKEND_H_
