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


// The compatibility-mode backend (emu_compat32.h) as mldr's CPU backend for i386 guests on x86_64 hosts: the calls
// mldr makes of it (emu_bridge.h), which on aarch64 hosts emu_engine.cpp makes to the FEX backend library.

#include "emu_bridge.h"
#include "emu_compat32_internal.h"
#include "emu_elfcalls32.h"
#include <errno.h>
#include <stdio.h>

long emu_bridge32_dispatch(struct emu_i386_state* state)
{
	long ret;
	if (!emu_stub32_dispatch(state, &ret)) {
		dprintf(2, "[mldr/emu32] i386 call 0x%x into mldr has no stub: returning ENOSYS\n", state->eax);
		ret = -ENOSYS;
		state->eax = (uint32_t)ret;
	}
	state->unwind_thread = emu_elfcalls_has_pending_terminate() ? 1 : 0;
	return ret;
}

int emu_run_thread32(struct emu_i386_state* state, emu_syscall32_cb_t syscall_cb)
{
	struct emu_compat32_regs regs = {
		.eax = state->eax, .ebx = state->ebx, .ecx = state->ecx, .edx = state->edx,
		.esi = state->esi, .edi = state->edi, .ebp = state->ebp, .esp = state->esp,
		.eip = state->eip, .eflags = state->eflags,
	};
	return emu_compat32_run(&regs, syscall_cb);
}

int emu_run_callback32(uint32_t guest_fn, const uint32_t* args, size_t nargs, uint32_t* ret_eax,
	emu_syscall32_cb_t syscall_cb)
{
	const uint32_t ret = emu_compat32_call(guest_fn, args, nargs, syscall_cb);
	if (ret_eax)
		*ret_eax = ret;
	return 0;
}

uint32_t emu_invoke_guest_callback32(uint32_t guest_fn, const uint32_t* args, size_t nargs)
{
	return emu_compat32_call(guest_fn, args, nargs, emu_bridge32_dispatch);
}

// The i386 elf_calls layer takes these around a fork. With FEX they also hold the x86_64 guest's tables and the
// backend library's locks (emu_elfcalls.c), and reset the guest signal state mldr keeps (emu_syscall.c). Here the
// guest's signal actions, which a child keeps as they are, are the only shared state that changes while the guest
// runs (emu_compat32_signals.c).
void emu_elfcalls_fork_lock(void)
{
	emu_compat32_signals_fork_lock();
}

void emu_elfcalls_fork_unlock(bool is_child)
{
	emu_compat32_signals_fork_unlock(is_child);
}

#if !DARLING_EMU_GUEST_PPC
// (with PowerPC guests, the guest signal layer of emu_syscall.c is linked in, and has its own)
void emu_signals_after_fork_child(void)
{
}
#endif
