#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include "emu_bridge.h"
#if DARLING_EMU_COMPAT32
#include "emu_compat32.h"
#else
#include "emu_syscall32.h"
#endif
#include "../loader.h"
#include <stdio.h>
#include <string.h>
#include <unistd.h>

// What answers the guest's traps into mldr: with FEX, every `int $0x80` (the Linux syscalls are translated); in
// compatibility mode only the stubs' calls, as the kernel takes the guest's syscalls itself.
#if DARLING_EMU_COMPAT32
#define GUEST32_SYSCALL_CB emu_bridge32_dispatch
#else
#define GUEST32_SYSCALL_CB emu_linux_syscall32_dispatch
#endif

// An i386 image's main thread: the entry point of the image (or of its dynamic linker) on the stack stack.c prepared,
// run by the backend until it exits. The entry state is what the kernel gives a new Darwin i386 process: only esp, eip and
// the always-set bit of eflags (plus the interrupt flag) are meaningful.
void emu_start_main_thread32(struct load_results* lr)
{
	if (lr->entry_point > UINT32_MAX || lr->stack_top > UINT32_MAX) {
		fprintf(stderr, "mldr: the i386 entry point 0x%lx or stack 0x%lx is not below 4 GiB\n", lr->entry_point,
			lr->stack_top);
		_exit(1);
	}

	struct emu_i386_state state;
	memset(&state, 0, sizeof(state));
	state.eip = (uint32_t)lr->entry_point;
	state.esp = (uint32_t)lr->stack_top;
	state.eflags = 0x202;
	int rc = emu_run_thread32(&state, GUEST32_SYSCALL_CB);
	emu_elfcalls_flush_deferred_terminate();
	_exit(rc);
}

void emu_start_darling_thread32(void* pth, int port, uintptr_t real_entry, uintptr_t arg1,
	uintptr_t arg2, uintptr_t arg3, uintptr_t entry_point, uintptr_t stack_ptr)
{
	uintptr_t top = (stack_ptr & ~(uintptr_t)15) - 8;
	if (entry_point > UINT32_MAX || stack_ptr > UINT32_MAX || top < 28) {
		fprintf(stderr, "mldr: i386 thread entry 0x%lx or stack 0x%lx is out of range\n",
			(unsigned long)entry_point, (unsigned long)stack_ptr);
		_exit(1);
	}
	uint32_t* sp = (uint32_t*)(top - 28);
	sp[0] = 0;
	sp[1] = (uint32_t)(uintptr_t)pth;
	sp[2] = (uint32_t)port;
	sp[3] = (uint32_t)real_entry;
	sp[4] = (uint32_t)arg1;
	sp[5] = (uint32_t)arg2;
	sp[6] = (uint32_t)arg3;

	struct emu_i386_state state;
	memset(&state, 0, sizeof(state));
	state.eip = (uint32_t)entry_point;
	state.esp = (uint32_t)(uintptr_t)sp;
	state.eflags = 0x202;

	int rc = emu_run_thread32(&state, GUEST32_SYSCALL_CB);
	emu_elfcalls_flush_deferred_terminate();
	_exit(rc);
}
