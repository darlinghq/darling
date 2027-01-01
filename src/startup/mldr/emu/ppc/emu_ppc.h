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

#ifndef _MLDR_EMU_PPC_H_
#define _MLDR_EMU_PPC_H_

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

struct load_results;
struct emu_ppc_cpu;
struct emu_hl_guest_call;

// The processor a PowerPC guest runs on: a G3 (750), or a G4 (7400), which has AltiVec
enum emu_ppc_model {
	EMU_PPC_MODEL_G3 = 3,
	EMU_PPC_MODEL_G4 = 4,
};

// The processor of this process: DARLING_PPC_CPU (G3 or G4), or the default, a G4 on x86-64 hosts and a G3 on others
enum emu_ppc_model emu_ppc_model(void);
// "no backend library NAME" if the backend is in none of the places it is looked for, else NULL
const char* emu_ppc_missing_backend(void);

// PowerPC guests (lr->emulated_ppc): 32-bit PowerPC Mach-O images run by the PowerPC CPU backend
// (emu_ppc_backend.h) in this 64-bit mldr, in the guest memory of the 32-bit guests (emu_guest_alloc32.h).
//
// The guest's Darling libsystem_kernel talks to mldr as an i386 guest does, through the i386 Linux syscalls
// (emu_syscall32.h), with the i386 numbers and structures in little-endian byte order. It makes them with
// "sc 1" (an sc whose LEV field is 1): r0 holds the number and r3 to r8 the arguments (ebx, ecx, edx, esi, edi,
// ebp), and r3 gets the result. A plain sc, a Darwin system call made by the program itself, is not supported.

// Maps the commpage of a 32-bit PowerPC process at 0xffff8000, where Mac OS X has it, and returns its address.
// Exits the process if it cannot be mapped.
uint32_t emu_ppc_commpage_setup(void);
// Top of the main thread's stack for a 32-bit PowerPC process: leaves [0xfffe0000, 0xffff8000) unmapped below the
// commpage so libobjc can place the -fobjc-direct-dispatch trampoline at 0xfffeff00 on 4/8/16 KiB hosts.
#define PPC_MAIN_STACK_TOP 0xfffe0000U
// The time base that mftb reads runs at 25 MHz on CLOCK_MONOTONIC: a tick is 40 ns, which the commpage tells the
// guest (_COMM_PAGE_TIMEBASE_NS), so that mach_absolute_time() can be the time base itself (mach_timebase_info 40/1).
#define TIME_BASE_NS_PER_TICK 40

// Whether a PowerPC guest can run on a host with this page size: a power of two from 4096 to 16384.
int emu_ppc_host_page_size_ok(long host_page_size);

// Runs the main thread of a PowerPC image from its entry point; does not return.
void emu_ppc_start_main_thread(struct load_results* lr) __attribute__((noreturn));

// Runs a thread that darling_thread_create made (elfcalls/threads.c), on the calling host thread: libpthread's entry
// point `entry_point` with the thread `pth`, its port `port`, the start routine `real_entry` and `arg1` to `arg3`, on
// the stack below `stack_ptr`, with `tsd_base` as SPR 259. Does not return: the thread ends through
// darling_thread_terminate.
void emu_ppc_start_darling_thread(void* pth, int port, uintptr_t real_entry, uintptr_t arg1, uintptr_t arg2,
	uintptr_t arg3, uintptr_t entry_point, uintptr_t stack_ptr, uintptr_t tsd_base) __attribute__((noreturn));

// Calls guest function `fn` on the calling host thread, with r3 to r10 set to gpr[0..ngpr), f1 to f13 to the IEEE double
// bits fpr[0..nfpr), and `nstack` more words of the parameter area (the words after the eight that r3 to r10 stand
// for); it runs below the guest code this thread is in, or on the thread's callback stack. *out (if not NULL) gets the
// registers it returned with.
void emu_ppc_call_guest(uint32_t fn, const uint32_t* gpr, size_t ngpr, const uint64_t* fpr, size_t nfpr,
	const uint32_t* stack, size_t nstack, struct emu_ppc_cpu* out);

// Host-library calls (emu_ppc_hostlib.c). A call of a host function through the dlsym stub of `slot`: its arguments,
// from cpu, go into an i386 frame at guest address `frame` (EMU_PPC_HOST_CALL_FRAME bytes), and the shared dispatcher's
// results into r3, r4 or f1.
#define EMU_PPC_HOST_CALL_FRAME 260
void emu_ppc_host_call(struct emu_ppc_cpu* cpu, uint32_t slot, uint32_t frame);
// How the bridge calls a guest function (emu_hostlib32_set_guest)
struct emu_hl_guest_result emu_ppc_invoke_guest(const struct emu_hl_guest_call* call);

// Signals (emu_ppc_signals.c). The guest's handlers run at the safe points the backend gives (its interrupt callback),
// and at the return of a system call.
struct emu_signal_request;
// A fault of the guest's own code, as the guest's handler gets it: the signal, its si_code and si_addr, and what the
// machine context's exception state holds (the data address, the DSISR and the interrupt vector, as on a PowerPC)
struct emu_ppc_fault {
	int sig;
	int code;
	uint32_t addr;
	uint32_t dar;
	uint32_t dsisr;
	uint32_t exception;
};
// Whether guest code runs on the calling thread (what a host signal handler may ask)
int emu_ppc_thread_runs_guest(void);
// Installs the signal layer: `interrupt` is the backend's darling_ppc_interrupt, `restorer` the sigreturn trampoline
// of a handler that gives none.
void emu_ppc_signals_init(void (*interrupt)(void), uint32_t restorer);
// Builds the frame of the handler of `req` on the guest's stack and moves cpu to the handler; false if the frame cannot
// be written (the process ends with SIGSEGV then).
int emu_ppc_signals_deliver(struct emu_ppc_cpu* cpu, const struct emu_signal_request* req,
	const struct emu_ppc_fault* fault);
// The handlers that the return of a system call has `req` for. `ret` is its result; frame_restored says that the call
// was rt_sigreturn, which has put back the registers of the context its handler interrupted.
int emu_ppc_signals_syscall_return(struct emu_ppc_cpu* cpu, const struct emu_signal_request* req, long ret,
	bool frame_restored);
// The handlers of the signals that wait for the guest, at a safe point.
int emu_ppc_signals_poll(struct emu_ppc_cpu* cpu);
// The handler of a fault of the guest's code; 0 if the process is to end with it (there is none, or it is blocked).
int emu_ppc_signals_fault(struct emu_ppc_cpu* cpu, const struct emu_ppc_fault* fault);
// The registers of the code that the signal handlers running on this thread interrupted, the innermost last: `*count` of them, up to
// `max`, copied to `out`. For the program counter dump of DARLING_PPC_TRACE=pcdump, which shows where a fault happened from inside the
// handler that reports it.
void emu_ppc_signals_interrupted(struct emu_ppc_cpu* out, unsigned int max, unsigned int* count);
// The registers of the system call that runs on this thread, for the context rt_sigreturn restores; NULL after it.
void emu_ppc_signals_set_current(struct emu_ppc_cpu* cpu);
struct emu_ppc_cpu* emu_ppc_signals_current(void);

// Misaligned accesses (emu_ppc_align.c). For an EMU_PPC_EXCEPTION_ALIGNMENT at cpu->pc: carries out a misaligned
// floating-point load or store, lmw or stmw, as the system does for the program, and moves cpu->pc past it. An access
// of guest memory that is not there is EMU_PPC_ALIGN_FAULT, with its address in *fault_address; any other instruction
// (lwarx, stwcx.) is not emulated. Nothing in cpu changes unless the result is EMU_PPC_ALIGN_DONE.
enum emu_ppc_align_result {
	EMU_PPC_ALIGN_DONE,
	EMU_PPC_ALIGN_FAULT,
	EMU_PPC_ALIGN_NOT_EMULATED,
};
enum emu_ppc_align_result emu_ppc_emulate_misaligned(struct emu_ppc_cpu* cpu, uint32_t* fault_address);
// POWER instructions (emu_ppc_power.c). For an EMU_PPC_EXCEPTION_PROGRAM with the illegal-instruction or privileged-instruction cause at cpu->pc (a processor without MQ reports its SPR 0 as the latter): carries out
// an instruction that the PowerPC 601 has and later processors do not (mfspr and mtspr of MQ, mul, div, divs, doz, abs, nabs; forms with
// OE = 0), as the Mac OS kernel did for the program, and moves cpu->pc past it. Any other instruction is not emulated, and nothing in cpu
// has changed.
enum emu_ppc_power_result {
	EMU_PPC_POWER_DONE,
	EMU_PPC_POWER_NOT_EMULATED,
};
enum emu_ppc_power_result emu_ppc_emulate_power(struct emu_ppc_cpu* cpu);
// The low-memory window of a classic process (emu_ppc_lowmem.c). emu_ppc_lowmem_register makes the guest addresses
// [0, length) a window served by the backing store at the guest address `backing` (length 0 removes it). For an
// EMU_PPC_EXCEPTION_DATA at cpu->pc, emu_ppc_lowmem_access carries out an integer load or store that lies in the
// window against the backing store and moves cpu->pc past it; anything else, or no window, is NOT_HANDLED, and nothing in
// cpu has changed.
enum emu_ppc_lowmem_result {
	EMU_PPC_LOWMEM_DONE,
	EMU_PPC_LOWMEM_NOT_HANDLED,
};
void emu_ppc_lowmem_register(uint32_t backing, uint32_t length);
enum emu_ppc_lowmem_result emu_ppc_lowmem_access(struct emu_ppc_cpu* cpu);
// The clock of the vertical retrace tasks (emu_ppc_tick.c). emu_ppc_tick_start makes the calling thread the one whose guest runs
// `fn` at the safe points that follow a tick: a host thread adds one to the big-endian 32-bit word at the guest address `counter`
// every `period_ns` nanoseconds and asks the thread for its interrupt callback, which calls emu_ppc_tick_safe_point. A second start
// replaces the first; false if the clock cannot start. emu_ppc_tick_stop ends it.
bool emu_ppc_tick_start(uint32_t fn, uint32_t counter, uint32_t period_ns);
void emu_ppc_tick_stop(void);
// At a safe point of the calling thread (the interrupt callback): the guest function to call, with the interrupted program counter as
// its parameter, if a tick is pending for this thread; else 0. A pending tick is handed out once.
uint32_t emu_ppc_tick_take(void);
// The backend's darling_ppc_thread_id and darling_ppc_interrupt_thread (emu_ppc_backend.h), which the tick uses; set once the
// backend is loaded
void emu_ppc_tick_set_backend(uint64_t (*thread_id)(void), void (*interrupt_thread)(uint64_t));

// The conversions of a floating-point load single and store single between a single-precision word and the bits of a
// floating-point register (a double)
uint64_t emu_ppc_single_to_double(uint32_t word);
uint32_t emu_ppc_double_to_single(uint64_t bits);

#endif // _MLDR_EMU_PPC_H_
