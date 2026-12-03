#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include "fex_bridge.h"
#include "fex_syscall32.h"
#include "../loader.h"
#include <stdio.h>
#include <string.h>
#include <unistd.h>

// An i386 image's main thread: the entry point of the image (or of its dynamic linker) on the stack stack.c prepared,
// run by the shim until it exits. The entry state is what the kernel gives a new Darwin i386 process: only esp, eip and
// the always-set bit of eflags (plus the interrupt flag) are meaningful.
void fex_start_main_thread32(struct load_results* lr)
{
	if (lr->entry_point > UINT32_MAX || lr->stack_top > UINT32_MAX) {
		fprintf(stderr, "mldr: the i386 entry point 0x%lx or stack 0x%lx is not below 4 GiB\n", lr->entry_point,
			lr->stack_top);
		_exit(1);
	}

	struct fex_i386_state state;
	memset(&state, 0, sizeof(state));
	state.eip = (uint32_t)lr->entry_point;
	state.esp = (uint32_t)lr->stack_top;
	state.eflags = 0x202;
	_exit(fex_run_thread32(&state, fex_linux_syscall32_dispatch));
}
