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
#include "../emu_bridge.h"
#include "../emu_elfcalls32.h"
#include "../emu_guest_alloc32.h"
#include "../emu_syscall32.h"
#include "../../elfcalls/elfcalls.h"
#include "../../loader.h"
#include <dlfcn.h>
#include <stddef.h>
#include <sys/mman.h>
#include <limits.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#define BACKEND_LIB "libdarling-ppc.so"
#define BACKEND_ENV "DARLING_EMU_BACKEND_PPC"

// The time base runs at 25 MHz: mach_timebase_info is then 40/1, exactly.
#define TIME_BASE_NS_PER_TICK 40

static emu_ppc_run_fn g_run;

static bool try_backend(const char* path)
{
	void* handle = dlopen(path, RTLD_NOW | RTLD_LOCAL);
	if (handle == NULL)
		return false;
	emu_ppc_abi_version_fn version = (emu_ppc_abi_version_fn)dlsym(handle, "darling_ppc_abi_version");
	emu_ppc_run_fn run = (emu_ppc_run_fn)dlsym(handle, "darling_ppc_run");
	if (version == NULL || run == NULL || version() != EMU_PPC_BACKEND_ABI_VERSION) {
		fprintf(stderr, "mldr: %s is not a PowerPC backend of this build of mldr (ABI %u)\n", path,
			EMU_PPC_BACKEND_ABI_VERSION);
		dlclose(handle);
		return false;
	}
	g_run = run;
	return true;
}

// The backend is installed next to mldr's libraries, as the FEX backend is (emu_engine.cpp): mldr is both
// <prefix>/libexec/darling/bin/mldr and <prefix>/libexec/darling/usr/libexec/darling/mldr.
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
				if (snprintf(path, sizeof(path), "%s%s", self, relative[i]) < (int)sizeof(path) && try_backend(path))
					return;
			}
		}
	}
	if (try_backend(INSTALL_PREFIX "/libexec/darling/lib/" BACKEND_LIB) || try_backend(BACKEND_LIB))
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

// The frame an elf_calls entry reads its arguments from, as an i386 function would (emu_elfcalls32_dispatch): the
// return address, then the arguments, little-endian. One per thread, in guest memory.
static __thread uint32_t t_elf_call_frame;

static void elf_call_unsupported(struct emu_ppc_cpu* cpu, uint32_t index, const char* why)
{
	fprintf(stderr, "mldr: elf_calls entry %u of the PowerPC program is not supported yet (%s)\n", index, why);
	cpu->gpr[3] = 0;
}

// A stub of the ppc elf_calls table (emu_elfcalls32_ppc_table): the arguments are in r3 and up, as the C calling
// convention puts them
static enum emu_ppc_next ppc_elf_call(struct emu_ppc_cpu* cpu, uint32_t index)
{
	switch (index) {
	case ELF_CALL_INDEX(darling_thread_create):
		// its callbacks are guest code, which the i386 dispatcher calls as i386 code
		elf_call_unsupported(cpu, index, "PowerPC threads");
		return EMU_PPC_CONTINUE;
	case ELF_CALL_INDEX(dlsym):
	case ELF_CALL_INDEX(dlsym_fatal):
		// the i386 dispatcher returns i386 stubs of the host function
		elf_call_unsupported(cpu, index, "calls into host libraries");
		return EMU_PPC_CONTINUE;
	}

	if (t_elf_call_frame == 0) {
		void* frame = emu_guest32_host_mmap(NULL, 4096, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
		if (frame == MAP_FAILED) {
			fprintf(stderr, "mldr: no memory below 4 GiB for the elf_calls frame of a PowerPC thread\n");
			die_with_signal(SIGKILL);
		}
		t_elf_call_frame = (uint32_t)(uintptr_t)frame;
	}
	uint32_t* frame = (uint32_t*)(uintptr_t)t_elf_call_frame;
	frame[0] = 0;
	for (int i = 0; i < ELF_CALL_MAX_ARGS && 3 + i <= 10; i++)
		frame[1 + i] = cpu->gpr[3 + i];

	struct emu_i386_state state;
	memset(&state, 0, sizeof(state));
	state.eax = DARLING_EMU_ELFCALL_SYSCALL_BASE + index;
	state.esp = t_elf_call_frame;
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

static enum emu_ppc_next ppc_system_call(struct emu_ppc_cpu* cpu, uint32_t inst)
{
	const uint32_t lev = (inst >> 5) & 0x7f;
	if (lev == 2) {
		// libsystem_kernel sets the thread's TSD base, which the guest reads as SPR 259 but cannot write
		cpu->tsd_base = cpu->gpr[3];
		return EMU_PPC_CONTINUE;
	}
	if (lev == 1 && cpu->gpr[0] - DARLING_EMU_ELFCALL_SYSCALL_BASE < DARLING_EMU_ELFCALL_COUNT)
		return ppc_elf_call(cpu, cpu->gpr[0] - DARLING_EMU_ELFCALL_SYSCALL_BASE);
	if (lev != 1) {
		fprintf(stderr, "mldr: the PowerPC program made a Darwin system call itself (sc at 0x%08x, r0 = %d), "
			"which Darling does not support\n", cpu->pc - 4, (int32_t)cpu->gpr[0]);
		die_with_signal(SIGSYS);
	}

	struct emu_i386_state state;
	memset(&state, 0, sizeof(state));
	state.eax = cpu->gpr[0];
	state.ebx = cpu->gpr[3];
	state.ecx = cpu->gpr[4];
	state.edx = cpu->gpr[5];
	state.esi = cpu->gpr[6];
	state.edi = cpu->gpr[7];
	state.ebp = cpu->gpr[8];
	emu_linux_syscall32_dispatch(&state);
	cpu->gpr[3] = state.eax;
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

static enum emu_ppc_next ppc_exception(struct emu_ppc_cpu* cpu, enum emu_ppc_exception kind, uint32_t cause,
	uint32_t address)
{
	int sig;
	const char* what;
	switch (kind) {
	case EMU_PPC_EXCEPTION_PROGRAM:
		if (cause & EMU_PPC_CAUSE_TRAP) {
			sig = SIGTRAP;
			what = "a trap";
		} else if (cause & EMU_PPC_CAUSE_FLOATING_POINT) {
			sig = SIGFPE;
			what = "a floating-point exception";
		} else {
			sig = SIGILL;
			what = (cause & EMU_PPC_CAUSE_PRIVILEGED) ? "a privileged instruction" : "an illegal instruction";
		}
		break;
	case EMU_PPC_EXCEPTION_ALIGNMENT:
		sig = SIGBUS;
		what = "a misaligned access";
		break;
	default:
		sig = SIGSEGV;
		what = "an invalid access";
		break;
	}
	// The guest's signal handlers are not run yet: the process ends with the signal, as one without a handler for it.
	fprintf(stderr, "mldr: the PowerPC program stopped on %s at 0x%08x (address 0x%08x)\n", what, cpu->pc, address);
	print_guest_callers(cpu);
	die_with_signal(sig);
}

static uint64_t ppc_time_base(void)
{
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	return ((uint64_t)ts.tv_sec * 1000000000ULL + (uint64_t)ts.tv_nsec) / TIME_BASE_NS_PER_TICK;
}

static const struct emu_ppc_host_ops g_ops = {
	.system_call = ppc_system_call,
	.exception = ppc_exception,
	.time_base = ppc_time_base,
};

void emu_ppc_start_main_thread(struct load_results* lr)
{
	if (lr->entry_point > UINT32_MAX || lr->stack_top > UINT32_MAX) {
		fprintf(stderr, "mldr: the PowerPC entry point 0x%lx or stack 0x%lx is not below 4 GiB\n", lr->entry_point,
			lr->stack_top);
		_exit(1);
	}
	load_backend();

	// What the kernel gives a new Darwin PowerPC process: r1 points at the Mach-O header address (for the
	// dynamic linker) followed by argc, argv, envp and the apple strings (stack.c).
	struct emu_ppc_cpu cpu;
	memset(&cpu, 0, sizeof(cpu));
	cpu.pc = (uint32_t)lr->entry_point;
	cpu.gpr[1] = (uint32_t)lr->stack_top;
	g_run(&cpu, &g_ops);
	emu_elfcalls_flush_deferred_terminate();
	_exit(0);
}
