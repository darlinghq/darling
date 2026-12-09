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

#ifndef _MLDR_EMU_PPC_TRACE_H_
#define _MLDR_EMU_PPC_TRACE_H_

#include <stddef.h>
#include <stdint.h>

struct emu_ppc_cpu;

// Tracing and diagnostics of PowerPC guests, chosen with the environment variable DARLING_PPC_TRACE: a list of options
// separated by commas or spaces. Unset or empty, nothing is traced and the cost is a test of one flag.
//   calls      each call of a host library function (the bridged libraries) by the guest, with its arguments and result
//   syscalls   each system call the guest makes, with its number (the i386 Linux one) and arguments, and its result
//   traps      read by the classic Toolbox layer in the guest (LaunchCFMApp): the traps of 68k code
//   pcdump     the program counter dump (below); pcdump=<seconds> also dumps every that many seconds
// The lines go to the file DARLING_PPC_TRACE_OUT (appended to) if it is set and can be opened, else to the standard error
// stream. The guest side (LaunchCFMApp, tests/ppc-trace) reads the same two variables; a file outside the guest's own file
// system is named as /Volumes/SystemRoot/<path>, which mldr opens as <path>, so that one name serves both.
#define EMU_PPC_TRACE_CALLS 1U
#define EMU_PPC_TRACE_SYSCALLS 2U
#define EMU_PPC_TRACE_TRAPS 4U
#define EMU_PPC_TRACE_PCDUMP 8U

// The options in effect (parsed on the first call; a word of the variable that names none is reported once)
uint32_t emu_ppc_trace_flags(void);

// Writes one line (a newline is added) to the trace output with a single write, so that lines of several threads and
// processes do not mix
void emu_ppc_trace_log(const char* format, ...) __attribute__((format(printf, 1, 2)));

// Where a thread is, as far as the dump is concerned: running guest code (EMU_PPC_HOST_NONE), or in mldr's code for a
// system call or a host call of the guest, which `cpu`, the registers the guest made it with, stays valid for
struct emu_ppc_trace_host {
	const struct emu_ppc_cpu* cpu;
	uint32_t kind;
	uint32_t arg;
};

#define EMU_PPC_HOST_NONE 0U
#define EMU_PPC_HOST_SYSCALL 1U
#define EMU_PPC_HOST_CALL 2U

// What mldr keeps in each thread that runs guest code, for the program counter dump: embedded in the thread's record.
// A call that blocks is how a dump finds a thread that does not run guest code at the moment: its registers are in
// `host` all the time, behind a sequence count (`generation` is odd while the owner changes it).
struct emu_ppc_trace_thread {
	struct emu_ppc_trace_thread* next;
	int tid;
	unsigned int number;
	uint32_t generation;
	struct emu_ppc_trace_host host;
	// A dump asks the thread for a snapshot at its next safe point with dump_request; the thread stores the registers in
	// `snapshot` and sets dump_done
	uint32_t dump_request;
	uint32_t dump_done;
	struct emu_ppc_cpu* snapshot;
};

// Called at the start of the first guest code of a process: reads the options, installs the dump signal, starts the
// dump thread. `interrupt` is the backend's darling_ppc_interrupt.
void emu_ppc_trace_init(void (*interrupt)(void));
int emu_ppc_trace_pcdump_enabled(void);

// A thread that runs guest code starts and ends (thread must stay valid until the second call)
void emu_ppc_trace_thread_register(struct emu_ppc_trace_thread* thread);
void emu_ppc_trace_thread_unregister(struct emu_ppc_trace_thread* thread);

// The thread's state changes to `cpu`, `kind` and `arg`, or goes back to what `previous` had (set returns it). A thread
// that is not traced (the dump is off) costs a test.
void emu_ppc_trace_host_set_slow(struct emu_ppc_trace_thread* thread, const struct emu_ppc_trace_host* now,
	struct emu_ppc_trace_host* previous);

static inline void emu_ppc_trace_host_set(struct emu_ppc_trace_thread* thread, const struct emu_ppc_cpu* cpu, uint32_t kind,
	uint32_t arg, struct emu_ppc_trace_host* previous)
{
	if (thread->tid == 0)
		return;
	const struct emu_ppc_trace_host now = { cpu, kind, arg };
	emu_ppc_trace_host_set_slow(thread, &now, previous);
}

static inline void emu_ppc_trace_host_restore(struct emu_ppc_trace_thread* thread, const struct emu_ppc_trace_host* previous)
{
	if (thread->tid == 0)
		return;
	emu_ppc_trace_host_set_slow(thread, previous, NULL);
}

// A safe point of the thread (the backend's interrupt callback): answers a dump's request
void emu_ppc_trace_safe_point(struct emu_ppc_trace_thread* thread, const struct emu_ppc_cpu* cpu);

// The guest registers a region of its address space for the dump to name (DARLING_EMU_PPC_TRACE_SYSCALL): r3 the
// start, r4 the length, r5 the address of a C string with the name
void emu_ppc_trace_region(const struct emu_ppc_cpu* cpu);

// With the dump on, the thread that raises a signal that ends a program (abort, a fault) is dumped as it does it: `reason` says what
// it does. A signal the program has a handler for is dumped too.
void emu_ppc_trace_dump_self(const struct emu_ppc_cpu* cpu, const char* reason);

// Calls of host library functions: `slot` is the dlsym stub the guest called
void emu_ppc_trace_host_call_begin(const struct emu_ppc_cpu* cpu, uint32_t slot);
void emu_ppc_trace_host_call_end(const struct emu_ppc_cpu* cpu, uint32_t slot);
void emu_ppc_trace_syscall_begin(const struct emu_ppc_cpu* cpu);
void emu_ppc_trace_syscall_end(uint32_t number, uint32_t r3);

#endif // _MLDR_EMU_PPC_TRACE_H_
