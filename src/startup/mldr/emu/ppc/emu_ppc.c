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

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include "emu_ppc.h"
#include "emu_ppc_backend.h"
#include "emu_ppc_trace.h"
#include "../emu_bridge.h"
#include "../emu_dlsym32.h"
#include "../emu_elfcalls32.h"
#include "../emu_hostlib32.h"
#include "../emu_guest_alloc32.h"
#include "../emu_syscall32.h"
#include "../../elfcalls/elfcalls.h"
#include "../../loader.h"
#include <dlfcn.h>
#include <errno.h>
#include <stdbool.h>
#include <stddef.h>
#include <sys/mman.h>
#include <limits.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include "../../slice_choice.h"

#define BACKEND_LIB "libdarling-ppc.so"
#define BACKEND_ENV "DARLING_EMU_BACKEND_PPC"

static emu_ppc_run_fn g_run;
static emu_ppc_interrupt_fn g_interrupt;
static emu_ppc_invalidate_fn g_invalidate;
static emu_ppc_protect_fn g_protect;
// the options of DARLING_PPC_TRACE (emu_ppc_trace.h), read before the first guest code runs
static uint32_t g_trace_flags;

// The hook of the guest's code changing (emu_syscall.c), which the backend's cores follow
static void invalidate_code(uint64_t start, uint64_t length, bool restore_prot)
{
	(void)restore_prot;
	g_invalidate(start, length);
}

static bool try_backend(const char* path)
{
	void* handle = dlopen(path, RTLD_NOW | RTLD_LOCAL);
	if (handle == NULL)
		return false;
	emu_ppc_abi_version_fn version = (emu_ppc_abi_version_fn)dlsym(handle, "darling_ppc_abi_version");
	emu_ppc_run_fn run = (emu_ppc_run_fn)dlsym(handle, "darling_ppc_run");
	emu_ppc_invalidate_fn invalidate = (emu_ppc_invalidate_fn)dlsym(handle, "darling_ppc_invalidate");
	emu_ppc_protect_fn protect = (emu_ppc_protect_fn)dlsym(handle, "darling_ppc_protect");
	emu_ppc_interrupt_fn interrupt = (emu_ppc_interrupt_fn)dlsym(handle, "darling_ppc_interrupt");
	emu_ppc_thread_id_fn thread_id = (emu_ppc_thread_id_fn)dlsym(handle, "darling_ppc_thread_id");
	emu_ppc_interrupt_thread_fn interrupt_thread = (emu_ppc_interrupt_thread_fn)dlsym(handle, "darling_ppc_interrupt_thread");
	emu_ppc_copy_fn copy = (emu_ppc_copy_fn)dlsym(handle, "darling_ppc_copy");
	if (version == NULL || run == NULL || invalidate == NULL || protect == NULL || interrupt == NULL ||
		thread_id == NULL || interrupt_thread == NULL || copy == NULL ||
		version() != EMU_PPC_BACKEND_ABI_VERSION) {
		fprintf(stderr, "mldr: %s is not a PowerPC backend of this build of mldr (ABI %u)\n", path,
			EMU_PPC_BACKEND_ABI_VERSION);
		dlclose(handle);
		return false;
	}
	g_run = run;
	g_invalidate = invalidate;
	g_protect = protect;
	g_interrupt = interrupt;
	emu_ppc_tick_set_backend(thread_id, interrupt_thread);
	emu_signals_set_protect_hook(g_protect);
	emu_signals_set_invalidate_hook(invalidate_code);
	// the guest's memory is the low 4 GiB
	emu_set_guest_copy(copy, UINT64_C(1) << 32);
	return true;
}

// Calls `use` on each place the backend may be installed, until one answers true. The backend is installed next to mldr's libraries, as the FEX backend is (emu_engine.cpp): mldr is both
// <prefix>/libexec/darling/bin/mldr and <prefix>/libexec/darling/usr/libexec/darling/mldr.
static bool search_backend(bool (*use)(const char*))
{
	char self[PATH_MAX];
	ssize_t len = readlink("/proc/self/exe", self, sizeof(self) - 1);
	if (len > 0) {
		self[len] = '\0';
		char* slash = strrchr(self, '/');
		if (slash != NULL) {
			*slash = '\0';
			static const char* const relative[] = { "/../lib/" BACKEND_LIB, "/../../../lib/" BACKEND_LIB };
			for (size_t i = 0; i < sizeof(relative) / sizeof(relative[0]); i++) {
				char path[PATH_MAX];
				if (snprintf(path, sizeof(path), "%s%s", self, relative[i]) < (int)sizeof(path) && use(path))
					return true;
			}
		}
	}
	return use(INSTALL_PREFIX "/libexec/darling/lib/" BACKEND_LIB) || use(BACKEND_LIB);
}

const char* emu_ppc_missing_backend(void)
{
	const char* override = getenv(BACKEND_ENV);
	const bool present = override != NULL && override[0] != '\0' ? mldr_library_present(override)
		: search_backend(mldr_library_present);
	return present ? NULL : "no backend library " BACKEND_LIB;
}

static void load_backend(void)
{
	const char* override = getenv(BACKEND_ENV);
	if (override != NULL && override[0] != '\0') {
		if (!try_backend(override)) {
			fprintf(stderr, "mldr: " BACKEND_ENV "=%s cannot be used: %s\n", override, dlerror());
			exit(1);
		}
		return;
	}

	if (search_backend(try_backend))
		return;

	fprintf(stderr, "mldr: cannot run PowerPC code: no usable " BACKEND_LIB " (set " BACKEND_ENV
		" to its path, or build Darling with src/external/dolphin-ppc)\n");
	exit(1);
}

// Ends the process with `sig`, as the kernel ends a process that has no handler for it.
static void __attribute__((noreturn)) die_with_signal(int sig)
{
	signal(sig, SIG_DFL);
	sigset_t set;
	sigemptyset(&set);
	sigaddset(&set, sig);
	sigprocmask(SIG_UNBLOCK, &set, NULL);
	raise(sig);
	_exit(128 + sig);
}

#define ELF_CALL_INDEX(field) (offsetof(struct elf_calls, field) / sizeof(void*))
// the most arguments an elf_calls entry takes (darling_thread_create)
#define ELF_CALL_MAX_ARGS 9
// the most arguments a guest function mldr calls takes in registers (r3 to r10)
#define GUEST_CALL_MAX_ARGS 8

// The PowerPC ABI of Mac OS X: a frame starts with the back chain, then the CR and LR save words and three more of the
// linkage area (24 bytes), then a word for each argument (the first eight are passed in r3 to r10). A function that
// calls none may use 224 bytes below r1 without a frame of its own.
#define FRAME_ARGS_OFFSET 24
#define MIN_FRAME_SIZE 64
#define RED_ZONE_SIZE 224

#define CALLBACK_STACK_SIZE (64 * 1024)

// What mldr keeps for each host thread that runs PowerPC code, made when the thread first needs it and freed when it
// ends.
struct ppc_thread {
	// below 4 GiB: a guard page, the callback stack, then the page of the elf_calls frame
	void* mapping;
	size_t mapping_size;
	// The stack of the guest functions mldr calls while no guest code runs on this thread (the callbacks of a new
	// thread before its entry point)
	uint32_t callback_stack_top;
	// The frame an elf_calls entry reads its arguments from, as an i386 function would (emu_elfcalls32_dispatch): the
	// return address, then the arguments, little-endian.
	uint32_t elf_call_frame;
	// r1 of the guest code whose system call this thread is answering; 0 when it is in none
	uint32_t guest_sp;
	// the TSD base (SPR 259) the guest set last on this thread
	uint32_t tsd_base;
	// how many guest functions mldr called (emu_ppc_call_guest) have not returned yet
	unsigned int calls;
	// where the thread is, for the program counter dump (emu_ppc_trace.h)
	struct emu_ppc_trace_thread trace;
};

static __thread struct ppc_thread* t_thread;
static pthread_key_t g_thread_key;
static pthread_once_t g_thread_key_once = PTHREAD_ONCE_INIT;

static void free_thread(void* p)
{
	struct ppc_thread* t = p;
	emu_ppc_trace_thread_unregister(&t->trace);
	emu_guest32_host_munmap(t->mapping, t->mapping_size);
	free(t);
}

static void make_thread_key(void)
{
	if (pthread_key_create(&g_thread_key, free_thread) != 0) {
		fprintf(stderr, "mldr: cannot create the thread key of the PowerPC threads\n");
		abort();
	}
}

static struct ppc_thread* current_thread(void)
{
	if (t_thread != NULL)
		return t_thread;
	pthread_once(&g_thread_key_once, make_thread_key);

	const size_t page = (size_t)sysconf(_SC_PAGESIZE);
	const size_t size = page + CALLBACK_STACK_SIZE + page;
	struct ppc_thread* t = calloc(1, sizeof(*t));
	uint8_t* map = emu_guest32_host_mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	if (t == NULL || map == MAP_FAILED) {
		fprintf(stderr, "mldr: no memory below 4 GiB for the stacks of a PowerPC thread\n");
		die_with_signal(SIGKILL);
	}
	mprotect(map, page, PROT_NONE); // guard below the callback stack
	t->mapping = map;
	t->mapping_size = size;
	t->callback_stack_top = (uint32_t)(uintptr_t)(map + page + CALLBACK_STACK_SIZE);
	t->elf_call_frame = t->callback_stack_top;
	pthread_setspecific(g_thread_key, t);
	t_thread = t;
	emu_ppc_trace_thread_register(&t->trace);
	return t;
}

#define SIGRETURN_STUB_OFFSET 16

// Where a guest function that mldr calls returns to: an "sc 3", which ends the run of the backend that called it.
static uint32_t g_return_stub;
// The trampoline a signal handler returns to, which the signal layer uses for a handler without one of its own
static uint32_t g_sigreturn_stub;
static pthread_once_t g_return_stub_once = PTHREAD_ONCE_INIT;

static void make_return_stub(void)
{
	const size_t page = (size_t)sysconf(_SC_PAGESIZE);
	void* stub = emu_guest32_host_mmap(NULL, page, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	if (stub == MAP_FAILED) {
		fprintf(stderr, "mldr: no memory below 4 GiB for the return stub of the PowerPC callbacks\n");
		die_with_signal(SIGKILL);
	}
	const uint32_t sc3 = __builtin_bswap32(0x44000062U);
	memcpy(stub, &sc3, sizeof(sc3));
	// li r0, 173 (rt_sigreturn of the i386 Linux ABI the guest's libsystem_kernel speaks); sc 1
	const uint32_t sigreturn_code[2] = { __builtin_bswap32(0x380000adU), __builtin_bswap32(0x44000022U) };
	memcpy((uint8_t*)stub + SIGRETURN_STUB_OFFSET, sigreturn_code, sizeof(sigreturn_code));
	mprotect(stub, page, PROT_READ | PROT_EXEC);
	emu_protect_code_range((uint64_t)(uintptr_t)stub, page, PROT_READ | PROT_EXEC);
	g_return_stub = (uint32_t)(uintptr_t)stub;
	g_sigreturn_stub = g_return_stub + SIGRETURN_STUB_OFFSET;
}

// A frame of `size` bytes (a multiple of 16, at least MIN_FRAME_SIZE) at the 16-byte aligned `top`, with a null back
// chain; returns its address, the r1 of a function called with it.
static uint32_t push_frame_of(uint32_t top, uint32_t size)
{
	const uint32_t sp = (top & ~15U) - size;
	memset((void*)(uintptr_t)sp, 0, size);
	return sp;
}

static uint32_t push_frame(uint32_t top)
{
	return push_frame_of(top, MIN_FRAME_SIZE);
}

// A stub of the ppc elf_calls table (emu_elfcalls32_ppc_table): the arguments are in r3 and up, as the C calling
// convention puts them
static enum emu_ppc_next ppc_elf_call(struct emu_ppc_cpu* cpu, uint32_t index)
{
	struct ppc_thread* t = current_thread();
	uint32_t* frame = (uint32_t*)(uintptr_t)t->elf_call_frame;
	memset(frame, 0, (1 + ELF_CALL_MAX_ARGS) * sizeof(uint32_t));
	for (int i = 0; i < GUEST_CALL_MAX_ARGS; i++)
		frame[1 + i] = cpu->gpr[3 + i];
	// the ninth argument, in the caller's frame: the stub makes none of its own
	uint32_t ninth;
	if (emu_copy_from_guest(&ninth, (const void*)(uintptr_t)(cpu->gpr[1] + FRAME_ARGS_OFFSET +
		GUEST_CALL_MAX_ARGS * sizeof(uint32_t)), sizeof(ninth)) == 0)
		frame[1 + GUEST_CALL_MAX_ARGS] = __builtin_bswap32(ninth);

	struct emu_i386_state state;
	memset(&state, 0, sizeof(state));
	state.eax = DARLING_EMU_ELFCALL_SYSCALL_BASE + index;
	state.esp = t->elf_call_frame;
	emu_elfcalls32_dispatch(index, &state);
	cpu->gpr[3] = state.eax;

	// what the call wrote through a pointer argument, in the host's byte order
	if (index == ELF_CALL_INDEX(inherited_nofile_limit) && (int32_t)cpu->gpr[3] == 0 && frame[1] != 0) {
		uint32_t limits[2];
		if (emu_copy_from_guest(limits, (const void*)(uintptr_t)frame[1], sizeof(limits)) == 0) {
			limits[0] = __builtin_bswap32(limits[0]);
			limits[1] = __builtin_bswap32(limits[1]);
			emu_copy_to_guest((void*)(uintptr_t)frame[1], limits, sizeof(limits));
		}
	}
	return state.unwind_thread ? EMU_PPC_STOP : EMU_PPC_CONTINUE;
}

static enum emu_ppc_next ppc_linux_call(struct emu_ppc_cpu* cpu, uint32_t lev);

int emu_ppc_thread_runs_guest(void)
{
	return t_thread != NULL;
}

static enum emu_ppc_next ppc_system_call(struct emu_ppc_cpu* cpu, uint32_t inst)
{
	const uint32_t lev = (inst >> 5) & 0x7f;
	struct ppc_thread* t = current_thread();
	if (lev == 2) {
		// libsystem_kernel sets the thread's TSD base, which the guest reads as SPR 259 but cannot write
		cpu->tsd_base = cpu->gpr[3];
		t->tsd_base = cpu->gpr[3];
		return EMU_PPC_CONTINUE;
	}
	if (lev == 3 && t->calls != 0 && cpu->pc - 4 == g_return_stub) {
		// a guest function mldr called returned (call_guest)
		return EMU_PPC_STOP;
	}

	// the guest functions mldr calls while it answers this call run below this frame
	const uint32_t outer_sp = t->guest_sp;
	t->guest_sp = cpu->gpr[1];
	// for the program counter dump: this thread is in mldr's code, with these registers, until the call returns
	struct emu_ppc_trace_host outer_state;
	const bool host_call = lev == 1 && cpu->gpr[0] - DARLING_EMU_DLSYM_SYSCALL_BASE < DARLING_EMU_DLSYM_MAX_SLOTS;
	emu_ppc_trace_host_set(&t->trace, cpu, host_call ? EMU_PPC_HOST_CALL : EMU_PPC_HOST_SYSCALL,
		host_call ? cpu->gpr[0] - DARLING_EMU_DLSYM_SYSCALL_BASE : cpu->gpr[0], &outer_state);
	const enum emu_ppc_next next = ppc_linux_call(cpu, lev);
	emu_ppc_trace_host_restore(&t->trace, &outer_state);
	t->guest_sp = outer_sp;
	return next;
}

// A call of a host function through its dlsym stub (emu_ppc_hostlib.c)
static enum emu_ppc_next ppc_host_call(struct emu_ppc_cpu* cpu, uint32_t slot)
{
	struct ppc_thread* t = current_thread();
	// its i386 frame is below the caller's red zone, and the guest functions the host calls meanwhile run below that
	const uint32_t frame = (cpu->gpr[1] - RED_ZONE_SIZE - EMU_PPC_HOST_CALL_FRAME) & ~15U;
	t->guest_sp = frame;
	if (g_trace_flags & EMU_PPC_TRACE_CALLS) {
		emu_ppc_trace_host_call_begin(cpu, slot);
		emu_ppc_host_call(cpu, slot, frame);
		emu_ppc_trace_host_call_end(cpu, slot);
		return EMU_PPC_CONTINUE;
	}
	emu_ppc_host_call(cpu, slot, frame);
	return EMU_PPC_CONTINUE;
}

// kill, tkill and tgkill of i386 Linux with a signal that ends a program unless it is handled: the dump of DARLING_PPC_TRACE=pcdump shows
// the thread that raises it, which is where an abort of the program comes from
static void dump_before_fatal_signal(const struct emu_ppc_cpu* cpu, uint32_t number)
{
	uint32_t sig = 0;
	if (number == 37 || number == 238) // kill(pid, sig), tkill(tid, sig)
		sig = cpu->gpr[4];
	else if (number == 270) // tgkill(tgid, tid, sig)
		sig = cpu->gpr[5];
	if (sig == SIGILL || sig == SIGTRAP || sig == SIGABRT || sig == SIGBUS || sig == SIGFPE || sig == SIGSEGV) {
		char reason[64];
		snprintf(reason, sizeof(reason), "raises signal %u", sig);
		emu_ppc_trace_dump_self(cpu, reason);
	}
}

static enum emu_ppc_next ppc_linux_call(struct emu_ppc_cpu* cpu, uint32_t lev)
{
	if (lev == 1 && cpu->gpr[0] - DARLING_EMU_ELFCALL_SYSCALL_BASE < DARLING_EMU_ELFCALL_COUNT)
		return ppc_elf_call(cpu, cpu->gpr[0] - DARLING_EMU_ELFCALL_SYSCALL_BASE);
	if (lev == 1 && cpu->gpr[0] - DARLING_EMU_DLSYM_SYSCALL_BASE < DARLING_EMU_DLSYM_MAX_SLOTS)
		return ppc_host_call(cpu, cpu->gpr[0] - DARLING_EMU_DLSYM_SYSCALL_BASE);
	if (lev == 1 && cpu->gpr[0] == DARLING_EMU_PPC_LOWMEM_SYSCALL) {
		// r3: the guest address of the backing store of the low-memory window, r4: the size of the window
		emu_ppc_lowmem_register(cpu->gpr[3], cpu->gpr[4]);
		cpu->gpr[3] = 0;
		return EMU_PPC_CONTINUE;
	}
	if (lev == 1 && cpu->gpr[0] == DARLING_EMU_PPC_TICK_SYSCALL) {
		// r3: the guest function the tick calls (0 stops the tick), r4: the guest address of the counter, r5: the period in ns
		if (cpu->gpr[3] == 0) {
			emu_ppc_tick_stop();
			cpu->gpr[3] = 0;
		} else {
			cpu->gpr[3] = emu_ppc_tick_start(cpu->gpr[3], cpu->gpr[4], cpu->gpr[5]) ? 0 : (uint32_t)-EINVAL;
		}
		return EMU_PPC_CONTINUE;
	}
	if (lev == 1 && cpu->gpr[0] == DARLING_EMU_PPC_TRACE_SYSCALL) {
		// r3 to r5: a region of guest memory and its name, for the program counter dump
		emu_ppc_trace_region(cpu);
		cpu->gpr[3] = 0;
		return EMU_PPC_CONTINUE;
	}
	if (lev != 1) {
		fprintf(stderr, "mldr: the PowerPC program made a Darwin system call itself (sc at 0x%08x, r0 = %d), "
			"which Darling does not support\n", cpu->pc - 4, (int32_t)cpu->gpr[0]);
		die_with_signal(SIGSYS);
	}

	const uint32_t number = cpu->gpr[0];
	if (g_trace_flags & EMU_PPC_TRACE_SYSCALLS)
		emu_ppc_trace_syscall_begin(cpu);
	if (g_trace_flags & EMU_PPC_TRACE_PCDUMP)
		dump_before_fatal_signal(cpu, number);
	struct emu_i386_state state;
	memset(&state, 0, sizeof(state));
	state.eax = cpu->gpr[0];
	state.ebx = cpu->gpr[3];
	state.ecx = cpu->gpr[4];
	state.edx = cpu->gpr[5];
	state.esi = cpu->gpr[6];
	state.edi = cpu->gpr[7];
	state.ebp = cpu->gpr[8];
	// the stack pointer, for sigaltstack to tell whether the caller runs on the alternate stack
	state.esp = cpu->gpr[1];
	struct emu_ppc_cpu* const outer_cpu = emu_ppc_signals_current();
	emu_ppc_signals_set_current(cpu);
	const long ret = emu_linux_syscall32_dispatch(&state);
	emu_ppc_signals_set_current(outer_cpu);
	if (state.signal_request != NULL) {
		// a signal handler runs as the call returns
		if (!emu_ppc_signals_syscall_return(cpu, state.signal_request, ret, state.frame_restored)) {
			fprintf(stderr, "mldr: the PowerPC program has no stack for its signal handler\n");
			die_with_signal(SIGSEGV);
		}
	} else if (!state.frame_restored) {
		cpu->gpr[3] = state.eax;
	}
	if (g_trace_flags & EMU_PPC_TRACE_SYSCALLS)
		emu_ppc_trace_syscall_end(number, cpu->gpr[3]);
	return state.unwind_thread ? EMU_PPC_STOP : EMU_PPC_CONTINUE;
}

// The return addresses on the guest's stack, for the report of a fault: LR, then the LR save word (8 bytes into the
// caller's frame) of each frame of the back chain that r1 starts. Reading stops at memory the guest cannot read.
static void print_guest_callers(const struct emu_ppc_cpu* cpu)
{
	fprintf(stderr, "mldr: called from 0x%08x", cpu->lr);
	uint32_t frame = cpu->gpr[1];
	for (int depth = 0; depth < 16 && frame != 0 && (frame & 3) == 0; depth++) {
		uint32_t back_chain;
		if (emu_copy_from_guest(&back_chain, (const void*)(uintptr_t)frame, sizeof(back_chain)) != 0)
			break;
		const uint32_t caller = __builtin_bswap32(back_chain);
		if (caller <= frame)
			break;
		uint32_t saved_lr;
		if (emu_copy_from_guest(&saved_lr, (const void*)(uintptr_t)(caller + 8), sizeof(saved_lr)) != 0)
			break;
		fprintf(stderr, ", 0x%08x", __builtin_bswap32(saved_lr));
		frame = caller;
	}
	fprintf(stderr, "\n");
}

// The si_code of a SIGSEGV for the access of `address`: the memory is not mapped (SEGV_MAPERR) or does not allow it
// (SEGV_ACCERR)
static int segv_code(uint32_t address)
{
	const uintptr_t page_size = (uintptr_t)sysconf(_SC_PAGESIZE);
	unsigned char vec;
	if (mincore((void*)((uintptr_t)address & ~(page_size - 1)), page_size, &vec) != 0 && errno == ENOMEM)
		return SEGV_MAPERR;
	return SEGV_ACCERR;
}

// The si_code of a SIGFPE for the exceptions the FPSCR reports (the architecture's invalid operation, overflow,
// underflow, zero divide and inexact bits)
static int fpe_code(uint32_t fpscr)
{
	if (fpscr & 0x20000000U)
		return FPE_FLTINV;
	if (fpscr & 0x04000000U)
		return FPE_FLTDIV;
	if (fpscr & 0x10000000U)
		return FPE_FLTOVF;
	if (fpscr & 0x08000000U)
		return FPE_FLTUND;
	if (fpscr & 0x02000000U)
		return FPE_FLTRES;
	return FPE_FLTINV;
}

// The interrupt vectors of the PowerPC architecture that a fault is reported with in the exception state
#define VECTOR_DSI 0x300
#define VECTOR_ALIGNMENT 0x600
#define VECTOR_PROGRAM 0x700

static enum emu_ppc_next ppc_exception(struct emu_ppc_cpu* cpu, enum emu_ppc_exception kind, uint32_t cause,
	uint32_t address)
{
	struct emu_ppc_fault fault = { .exception = VECTOR_DSI, .dar = address, .addr = address };
	const char* what;
	switch (kind) {
	case EMU_PPC_EXCEPTION_PROGRAM:
		// the POWER instructions of the 601 that the system carries out for the program (emu_ppc_power.c)
		if ((cause & (EMU_PPC_CAUSE_ILLEGAL | EMU_PPC_CAUSE_PRIVILEGED)) && emu_ppc_emulate_power(cpu) == EMU_PPC_POWER_DONE)
			return EMU_PPC_CONTINUE;
		fault.exception = VECTOR_PROGRAM;
		fault.dar = 0;
		fault.addr = cpu->pc;
		if (cause & EMU_PPC_CAUSE_TRAP) {
			fault.sig = SIGTRAP;
			fault.code = TRAP_BRKPT;
			what = "a trap";
		} else if (cause & EMU_PPC_CAUSE_FLOATING_POINT) {
			fault.sig = SIGFPE;
			fault.code = fpe_code(cpu->fpscr);
			what = "a floating-point exception";
		} else {
			fault.sig = SIGILL;
			fault.code = (cause & EMU_PPC_CAUSE_PRIVILEGED) ? ILL_PRVOPC : ILL_ILLOPC;
			what = (cause & EMU_PPC_CAUSE_PRIVILEGED) ? "a privileged instruction" : "an illegal instruction";
		}
		break;
	case EMU_PPC_EXCEPTION_ALIGNMENT:
		// the misaligned accesses that the system carries out for the program (emu_ppc_align.c)
		switch (emu_ppc_emulate_misaligned(cpu, &address)) {
		case EMU_PPC_ALIGN_DONE:
			return EMU_PPC_CONTINUE;
		case EMU_PPC_ALIGN_FAULT:
			fault.sig = SIGSEGV;
			fault.code = segv_code(address);
			what = "an invalid access";
			break;
		case EMU_PPC_ALIGN_NOT_EMULATED:
			fault.sig = SIGBUS;
			fault.code = BUS_ADRALN;
			fault.exception = VECTOR_ALIGNMENT;
			what = "a misaligned access";
			break;
		}
		fault.addr = fault.dar = address;
		break;
	case EMU_PPC_EXCEPTION_DATA:
		// an access of the low-memory window of a classic process (emu_ppc_lowmem.c)
		if (emu_ppc_lowmem_access(cpu) == EMU_PPC_LOWMEM_DONE)
			return EMU_PPC_CONTINUE;
		fault.sig = SIGSEGV;
		fault.code = segv_code(address);
		what = "an invalid access";
		break;
	default:
		fault.sig = SIGSEGV;
		fault.code = segv_code(address);
		what = "an invalid access";
		break;
	}
	const int sig = fault.sig;
	// The guest's handler for the signal, if it has one that is not blocked; it returns to run the instruction again,
	// or wherever it moved the context. Otherwise the process ends with the signal, as one without a handler for it.
	if (emu_ppc_signals_fault(cpu, &fault))
		return EMU_PPC_CONTINUE;
	fprintf(stderr, "mldr: the PowerPC program stopped on %s at 0x%08x (address 0x%08x)\n", what, cpu->pc, address);
	print_guest_callers(cpu);
	if (g_trace_flags & EMU_PPC_TRACE_PCDUMP)
		emu_ppc_trace_dump_self(cpu, "stopped on a fault");
	die_with_signal(sig);
}

static uint64_t ppc_time_base(void)
{
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	return ((uint64_t)ts.tv_sec * 1000000000ULL + (uint64_t)ts.tv_nsec) / TIME_BASE_NS_PER_TICK;
}

// The backend's safe point after a host signal: the handlers of the signals that wait for the guest
static enum emu_ppc_next ppc_interrupt(struct emu_ppc_cpu* cpu)
{
	// a program counter dump asked for this thread's registers (the backend's interrupt is its safe point)
	struct ppc_thread* t = current_thread();
	emu_ppc_trace_safe_point(&t->trace, cpu);
	// a tick of the vertical retrace clock: the guest's function runs on the interrupted code's stack, as a signal handler does, but
	// ahead of the handlers of the signals that wait (it takes the interrupted program counter, which a handler would have moved)
	const uint32_t tick_fn = emu_ppc_tick_take();
	if (tick_fn != 0) {
		const uint32_t pc = cpu->pc;
		const uint32_t outer_sp = t->guest_sp;
		t->guest_sp = cpu->gpr[1];
		emu_ppc_call_guest(tick_fn, &pc, 1, NULL, 0, NULL, 0, NULL);
		t->guest_sp = outer_sp;
	}
	if (!emu_ppc_signals_poll(cpu)) {
		fprintf(stderr, "mldr: the PowerPC program has no stack for its signal handler\n");
		die_with_signal(SIGSEGV);
	}
	return EMU_PPC_CONTINUE;
}

static const struct emu_ppc_host_ops g_ops = {
	.system_call = ppc_system_call,
	.exception = ppc_exception,
	.time_base = ppc_time_base,
	.interrupt = ppc_interrupt,
};

// Runs guest code on the selected processor
static void run_guest(struct emu_ppc_cpu* cpu)
{
	cpu->ppc_model = emu_ppc_model();
	g_run(cpu, &g_ops);
}

void emu_ppc_call_guest(uint32_t fn, const uint32_t* gpr, size_t ngpr, const uint64_t* fpr, size_t nfpr,
	const uint32_t* stack, size_t nstack, struct emu_ppc_cpu* out)
{
	struct ppc_thread* t = current_thread();
	pthread_once(&g_return_stub_once, make_return_stub);

	struct emu_ppc_cpu cpu;
	memset(&cpu, 0, sizeof(cpu));
	cpu.pc = fn;
	cpu.lr = g_return_stub;
	// the linkage area, then the parameter area: a word for each of r3 to r10, then the words passed in memory
	uint32_t size = (FRAME_ARGS_OFFSET + 4 * (GUEST_CALL_MAX_ARGS + (uint32_t)nstack) + 15) & ~15U;
	if (size < MIN_FRAME_SIZE)
		size = MIN_FRAME_SIZE;
	cpu.gpr[1] = push_frame_of(t->guest_sp != 0 ? t->guest_sp - RED_ZONE_SIZE : t->callback_stack_top, size);
	for (size_t i = 0; i < nstack; i++) {
		const uint32_t word = __builtin_bswap32(stack[i]);
		memcpy((void*)(uintptr_t)(cpu.gpr[1] + FRAME_ARGS_OFFSET + 4 * (GUEST_CALL_MAX_ARGS + i)), &word, 4);
	}
	for (size_t i = 0; i < ngpr && i < GUEST_CALL_MAX_ARGS; i++)
		cpu.gpr[3 + i] = gpr[i];
	for (size_t i = 0; i < nfpr && i < 13; i++)
		cpu.fpr[1 + i] = fpr[i];
	cpu.tsd_base = t->tsd_base;
	// the function runs with the vector registers, VSCR and VRSAVE of the code that made the system call, as a function
	// called on the thread would (what it does to them ends with the call: the caller goes on with its own registers)
	const struct emu_ppc_cpu* caller = emu_ppc_signals_current();
	if (caller != NULL) {
		cpu.vrsave = caller->vrsave;
		cpu.vector_valid = caller->vector_valid;
		if (caller->vector_valid) {
			cpu.vscr = caller->vscr;
			memcpy(cpu.vr, caller->vr, sizeof(cpu.vr));
		}
	}

	t->calls++;
	// the thread runs guest code again, for the program counter dump, until the function returns
	struct emu_ppc_trace_host outer_state;
	emu_ppc_trace_host_set(&t->trace, NULL, EMU_PPC_HOST_NONE, 0, &outer_state);
	run_guest(&cpu);
	emu_ppc_trace_host_restore(&t->trace, &outer_state);
	t->calls--;
	if (out != NULL)
		*out = cpu;
}

// Calls the guest function at `fn` with the arguments in `args` (r3 and up), and returns what it returns in r3
static uint32_t call_guest(uint32_t fn, const uint32_t* args, size_t nargs)
{
	struct emu_ppc_cpu out;
	emu_ppc_call_guest(fn, args, nargs, NULL, 0, NULL, 0, &out);
	return out.gpr[3];
}

// The callbacks a PowerPC program passes to darling_thread_create (struct darling_thread_create_callbacks, as
// big-endian addresses of PowerPC functions), as host functions that call them. A program has one or two such
// tables (for threads and for workqueue threads); each gets a slot, which it keeps.
#define CALLBACK_SLOTS 8U
enum { SLOT_FREE, SLOT_CLAIMED, SLOT_READY };
static struct {
	int state;
	uint32_t table;
	uint32_t fn[4];
} g_callback_slots[CALLBACK_SLOTS];

static unsigned int slot_thread_self_trap(unsigned int s)
{
	return call_guest(g_callback_slots[s].fn[0], NULL, 0);
}

static void slot_thread_set_tsd_base(unsigned int s, void* tsd_base, int unused)
{
	const uint32_t args[2] = { (uint32_t)(uintptr_t)tsd_base, (uint32_t)unused };
	call_guest(g_callback_slots[s].fn[1], args, 2);
}

static void slot_fd_call(unsigned int s, unsigned int which, int fd)
{
	const uint32_t arg = (uint32_t)fd;
	call_guest(g_callback_slots[s].fn[which], &arg, 1);
}

#define DEFINE_CALLBACK_SLOT(N) \
	static unsigned int slot_self_##N(void) { return slot_thread_self_trap(N); } \
	static void slot_tsd_##N(void* base, int unused) { slot_thread_set_tsd_base(N, base, unused); } \
	static void slot_guard_##N(int fd) { slot_fd_call(N, 2, fd); } \
	static void slot_unguard_##N(int fd) { slot_fd_call(N, 3, fd); }
DEFINE_CALLBACK_SLOT(0) DEFINE_CALLBACK_SLOT(1) DEFINE_CALLBACK_SLOT(2) DEFINE_CALLBACK_SLOT(3)
DEFINE_CALLBACK_SLOT(4) DEFINE_CALLBACK_SLOT(5) DEFINE_CALLBACK_SLOT(6) DEFINE_CALLBACK_SLOT(7)
#define CALLBACK_SLOT(N) { slot_self_##N, slot_tsd_##N, slot_guard_##N, slot_unguard_##N }
static const struct darling_thread_create_callbacks g_host_callbacks[CALLBACK_SLOTS] = {
	CALLBACK_SLOT(0), CALLBACK_SLOT(1), CALLBACK_SLOT(2), CALLBACK_SLOT(3),
	CALLBACK_SLOT(4), CALLBACK_SLOT(5), CALLBACK_SLOT(6), CALLBACK_SLOT(7),
};

static const struct darling_thread_create_callbacks* wrap_thread_callbacks(uint32_t table)
{
	uint32_t fn[4];
	if (emu_copy_from_guest(fn, (const void*)(uintptr_t)table, sizeof(fn)) != 0) {
		errno = EFAULT;
		return NULL;
	}
	for (unsigned int i = 0; i < 4; i++)
		fn[i] = __builtin_bswap32(fn[i]);

	for (unsigned int s = 0; s < CALLBACK_SLOTS; s++) {
		int state = __atomic_load_n(&g_callback_slots[s].state, __ATOMIC_ACQUIRE);
		if (state == SLOT_FREE && __atomic_compare_exchange_n(&g_callback_slots[s].state, &state, SLOT_CLAIMED, false,
			__ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {
			g_callback_slots[s].table = table;
			memcpy(g_callback_slots[s].fn, fn, sizeof(fn));
			__atomic_store_n(&g_callback_slots[s].state, SLOT_READY, __ATOMIC_RELEASE);
			return &g_host_callbacks[s];
		}
		// another thread may be filling the slot: the table can only be compared once it is ready
		while (state == SLOT_CLAIMED)
			state = __atomic_load_n(&g_callback_slots[s].state, __ATOMIC_ACQUIRE);
		if (state == SLOT_READY && g_callback_slots[s].table == table &&
			memcmp(g_callback_slots[s].fn, fn, sizeof(fn)) == 0)
			return &g_host_callbacks[s];
	}
	fprintf(stderr, "mldr: the PowerPC program passed more than %u callback tables for threads\n", CALLBACK_SLOTS);
	errno = ENOMEM;
	return NULL;
}

// The mappings below 4 GiB that exist when the guest starts, with the protection the host gave them (the images mldr's
// loader mapped, the stack, the pages mldr made for the guest). What the guest maps or changes later comes through the
// system calls.
static void report_initial_mappings(void)
{
	FILE* f = fopen("/proc/self/maps", "r");
	if (f == NULL)
		return;
	char line[512];
	while (fgets(line, sizeof(line), f) != NULL) {
		if (strchr(line, '\n') == NULL) {
			int c;
			while ((c = fgetc(f)) != '\n' && c != EOF) {}
		}
		unsigned long long start = 0;
		unsigned long long end = 0;
		char perms[8] = { 0 };
		if (sscanf(line, "%llx-%llx %7s", &start, &end, perms) != 3)
			continue;
		if (start >= 0x100000000ULL)
			break;
		if (end > 0x100000000ULL)
			end = 0x100000000ULL;
		if (end <= start)
			continue;
		int prot = PROT_NONE;
		if (perms[0] == 'r')
			prot |= PROT_READ;
		if (perms[1] == 'w')
			prot |= PROT_WRITE;
		if (perms[2] == 'x')
			prot |= PROT_EXEC;
		emu_protect_code_range((uint64_t)start, (uint64_t)(end - start), prot);
	}
	fclose(f);
}

// The main executable is mapped by mldr's loader, which gives its segments the protection they may have at most, not
// the one they start with. The backend takes the pages of the guest's code to be read-only only as far as it is told,
// so tell it the initial protection of the executable's segments, which is what a Darwin process has, before the
// executable runs (the images dyld maps later come through mmap and mprotect).
#define MACH_LC_SEGMENT 1
static void report_image_protection(uint32_t mh)
{
	const uint32_t* header = (const uint32_t*)(uintptr_t)mh;
	// a big-endian Mach-O header: magic, cputype, cpusubtype, filetype, ncmds, sizeofcmds, flags
	if (mh == 0 || __builtin_bswap32(header[0]) != 0xfeedface)
		return;
	uint32_t ncmds = __builtin_bswap32(header[4]);
	const uint8_t* cmd = (const uint8_t*)header + 28;
	for (uint32_t i = 0; i < ncmds; i++) {
		const uint32_t* lc = (const uint32_t*)cmd;
		const uint32_t size = __builtin_bswap32(lc[1]);
		if (size < 8)
			return;
		// struct segment_command: cmd, cmdsize, segname[16], vmaddr, vmsize, fileoff, filesize, maxprot, initprot
		if (__builtin_bswap32(lc[0]) == MACH_LC_SEGMENT && size >= 56) {
			const uint32_t vmaddr = __builtin_bswap32(lc[6]), vmsize = __builtin_bswap32(lc[7]);
			const int initprot = (int)__builtin_bswap32(lc[11]);
			// the Mach-O protection bits (read 1, write 2, execute 4) are the mmap ones
			if (vmsize != 0)
				g_protect(vmaddr, vmsize, initprot & (PROT_READ | PROT_WRITE | PROT_EXEC));
		}
		cmd += size;
	}
}

void emu_ppc_start_main_thread(struct load_results* lr)
{
	if (lr->entry_point > UINT32_MAX || lr->stack_top > UINT32_MAX) {
		fprintf(stderr, "mldr: the PowerPC entry point 0x%lx or stack 0x%lx is not below 4 GiB\n", lr->entry_point,
			lr->stack_top);
		_exit(1);
	}
	load_backend();
	g_trace_flags = emu_ppc_trace_flags();
	emu_ppc_trace_init(g_interrupt);
	// the main thread is one of the program counter dump's threads from the start
	(void)current_thread();
	pthread_once(&g_return_stub_once, make_return_stub);
	emu_ppc_signals_init(g_interrupt, g_sigreturn_stub);
	report_initial_mappings();
	// after the scan: the executable's segments start with less than the most they may have
	report_image_protection((uint32_t)lr->mh);

	emu_elfcalls32_set_thread_callbacks_wrapper(wrap_thread_callbacks);
	// the host-library bridge converts the guest's data as ppc32 data, and calls back through the interpreter
	emu_hostlib32_set_guest(EMU_HL_ABI_PPC32, emu_ppc_invoke_guest);

	// What the kernel gives a new Darwin PowerPC process: r1 points at the Mach-O header address (for the
	// dynamic linker) followed by argc, argv, envp and the apple strings (stack.c).
	struct emu_ppc_cpu cpu;
	memset(&cpu, 0, sizeof(cpu));
	cpu.pc = (uint32_t)lr->entry_point;
	cpu.gpr[1] = (uint32_t)lr->stack_top;
	run_guest(&cpu);
	emu_elfcalls_flush_deferred_terminate();
	_exit(0);
}

void emu_ppc_start_darling_thread(void* pth, int port, uintptr_t real_entry, uintptr_t arg1, uintptr_t arg2,
	uintptr_t arg3, uintptr_t entry_point, uintptr_t stack_ptr, uintptr_t tsd_base)
{
	if (entry_point > UINT32_MAX || stack_ptr > UINT32_MAX || stack_ptr < MIN_FRAME_SIZE + 16 ||
		(uintptr_t)pth > UINT32_MAX || real_entry > UINT32_MAX || arg1 > UINT32_MAX || arg2 > UINT32_MAX ||
		arg3 > UINT32_MAX || tsd_base > UINT32_MAX) {
		fprintf(stderr, "mldr: the PowerPC thread entry 0x%lx or stack 0x%lx is out of range\n",
			(unsigned long)entry_point, (unsigned long)stack_ptr);
		_exit(1);
	}
	struct ppc_thread* t = current_thread();
	t->tsd_base = (uint32_t)tsd_base;

	// libpthread's thread entry takes the thread, its port, the start routine, its argument, the stack and the flags,
	// in r3 to r8 as a C function would; it never returns.
	struct emu_ppc_cpu cpu;
	memset(&cpu, 0, sizeof(cpu));
	cpu.pc = (uint32_t)entry_point;
	cpu.gpr[1] = push_frame((uint32_t)stack_ptr);
	cpu.gpr[3] = (uint32_t)(uintptr_t)pth;
	cpu.gpr[4] = (uint32_t)port;
	cpu.gpr[5] = (uint32_t)real_entry;
	cpu.gpr[6] = (uint32_t)arg1;
	cpu.gpr[7] = (uint32_t)arg2;
	cpu.gpr[8] = (uint32_t)arg3;
	cpu.tsd_base = (uint32_t)tsd_base;
	run_guest(&cpu);
	// the thread ended itself (darling_thread_terminate), which ends this host thread here
	emu_elfcalls_flush_deferred_terminate();
	fprintf(stderr, "mldr: a PowerPC thread stopped without ending\n");
	abort();
}
