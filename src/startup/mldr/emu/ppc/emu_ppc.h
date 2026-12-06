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

#include <stdint.h>

struct load_results;

// PowerPC guests (lr->emulated_ppc): 32-bit PowerPC Mach-O images run by the PowerPC CPU backend
// (emu_ppc_backend.h) in this 64-bit mldr, in the guest memory of the 32-bit guests (emu_guest_alloc32.h).
//
// The guest's Darling libsystem_kernel talks to mldr as an i386 guest does, through the i386 Linux syscalls
// (emu_syscall32.h), with the i386 numbers and structures in little-endian byte order. It makes them with
// "sc 1" (an sc whose LEV field is 1): r0 holds the number and r3 to r8 the arguments (ebx, ecx, edx, esi, edi,
// ebp), and r3 gets the result. A plain sc, a Darwin system call made by the program itself, is not supported.

// Maps the commpage of a 32-bit PowerPC process at 0xffff8000, where Mac OS X has it, and returns its address (the
// top of the guest's main stack). Exits the process if it cannot be mapped.
uint32_t emu_ppc_commpage_setup(void);

// Runs the main thread of a PowerPC image from its entry point; does not return.
void emu_ppc_start_main_thread(struct load_results* lr) __attribute__((noreturn));

// Runs a thread that darling_thread_create made (elfcalls/threads.c), on the calling host thread: libpthread's entry
// point `entry_point` with the thread `pth`, its port `port`, the start routine `real_entry` and `arg1` to `arg3`, on
// the stack below `stack_ptr`, with `tsd_base` as SPR 259. Does not return: the thread ends through
// darling_thread_terminate.
void emu_ppc_start_darling_thread(void* pth, int port, uintptr_t real_entry, uintptr_t arg1, uintptr_t arg2,
	uintptr_t arg3, uintptr_t entry_point, uintptr_t stack_ptr, uintptr_t tsd_base) __attribute__((noreturn));

#endif // _MLDR_EMU_PPC_H_
