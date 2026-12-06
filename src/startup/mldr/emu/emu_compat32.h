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

#ifndef _MLDR_EMU_COMPAT32_H_
#define _MLDR_EMU_COMPAT32_H_

// The built-in CPU backend of x86_64 hosts: i386 guest code runs natively, in the processor's compatibility mode (a
// 32-bit code segment, CS 0x23), inside the 64-bit mldr process. It is the x86_64 counterpart of the FEX backend
// that aarch64 hosts load (emu_engine.cpp), and serves the same calls: emu_run_thread32, emu_run_callback32 and
// emu_invoke_guest_callback32 (emu_bridge.h). The loader, the i386 elf_calls table, the dlsym bridge and the guest
// memory allocator are the shared ones.
//
// What crosses between the modes:
// - The guest's Linux syscalls do not: they are `int $0x80`, which the x86_64 kernel answers with its ia32 compat
//   layer (32-bit structures, mmap below 4 GiB). Those that set up signal handling are the exception (see below).
// - Calls into mldr do: each elf_calls entry and dlsym'd host function is a 16-byte guest stub (emu_compat32_write_stub)
//   that loads its number into %eax and makes a far call through a gate below 4 GiB into 64-bit code. The 64-bit side
//   switches to the thread's host stack, gives the C library its FS base back, hands the call to the guest syscall
//   callback (the elf_calls/dlsym dispatcher) and returns with a far return.
// - mldr calls guest code (thread start, callbacks) by entering the 32-bit segment with iretq; the guest returns
//   through an exit gate (a far jump back into 64-bit code).
//
// Segment registers:
// - %gs belongs to the guest: i386 Darwin code keeps its TSD there, as on macOS (libsystem_kernel's
//   sys_thread_set_tsd_base, through set_thread_area). 64-bit code leaves %gs alone.
// - %fs belongs to this backend in guest code: a GDT TLS entry whose base is the thread's block (struct
//   emu_compat32_thread), so the 64-bit entry code finds it as %fs:0 without a syscall. The C library's FS base is
//   restored on every entry into 64-bit code (wrfsbase, or arch_prctl without FSGSBASE) and the backend's selector
//   loaded again on the way back. Guest code must not load %fs.
// - %ds and %es are set to the flat user data segment, which compatibility mode needs (a 64-bit process starts with
//   null selectors there).
//
// Signals: the guest's handlers are i386 code, which the kernel cannot be given (it would deliver their signals in the
// i386 ABI also while the thread runs 64-bit code). libsystem_kernel routes the guest's rt_sigaction, rt_sigprocmask and
// sigaltstack here (emu_compat32_signal_syscall), the kernel gets 64-bit handlers, and these build the i386 frames for
// signals that interrupt guest code; a signal that arrives while the thread runs 64-bit code waits for the way back into
// guest code (emu_compat32_signals.c). Crossings make no syscall for this. The C library's own signals (32 and 33) stay
// blocked on guest threads, where their handlers could find the backend's %fs.

#include <signal.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "emu_bridge.h"

#ifdef __cplusplus
extern "C" {
#endif

// Size of a guest stub, and of an entry of the stub tables that are shared with the FEX backend.
#define EMU_COMPAT32_STUB_SIZE 16U

// The guest's registers at a mode switch.
struct emu_compat32_regs {
	uint32_t eax, ebx, ecx, edx, esi, edi, ebp, esp;
	uint32_t eip, eflags;
};

// Whether the CPU and kernel let this process run 32-bit code: false (with the reason in `why`) when the kernel does
// not offer the ia32 syscall entry (booted with ia32_emulation=off, or built without it).
bool emu_compat32_supported(char* why, size_t why_size);

// Writes the guest stub of call number `nr` (EMU_COMPAT32_STUB_SIZE bytes): `movl $nr, %eax; lcall *gate; ret`.
// Sets the gates up on first use; aborts with a message if they cannot be mapped below 4 GiB.
void emu_compat32_write_stub(uint8_t* dst, uint32_t nr);

// Calls the guest function `fn` (cdecl) with `nargs` 32-bit arguments on the calling thread and returns its %eax.
// Nested inside a guest call into mldr, the guest's stack is used below that call's frame; otherwise a stack of the
// thread's own, below 4 GiB. `syscall_cb` answers the guest's calls into mldr made meanwhile.
uint32_t emu_compat32_call(uint32_t fn, const uint32_t* args, size_t nargs, emu_syscall32_cb_t syscall_cb);

// Runs guest code from `regs` (eip, esp, the general registers and eflags) on the calling thread until a call into mldr
// answers with unwind_thread set (darling_thread_terminate), then returns 0. `syscall_cb` answers the guest's calls.
int emu_compat32_run(const struct emu_compat32_regs* regs, emu_syscall32_cb_t syscall_cb);

// The guest syscall callback of this backend (emu_compat32_backend.c): the calls of the guest's stubs into mldr, the
// elf_calls entries (emu_elfcalls32.h) and the dlsym'd host functions (emu_dlsym32.h), by the number in state->eax.
// Stores the result in `state` and returns it; -ENOSYS for a number no stub has.
long emu_bridge32_dispatch(struct emu_i386_state* state);

// The guest's Linux syscall `nr` (i386 numbering) rt_sigaction, rt_sigprocmask or sigaltstack, which libsystem_kernel
// routes here (elf_calls linux_signal_syscall), with the syscall's first four arguments. Returns what the syscall would.
long emu_compat32_signal_syscall(uint32_t nr, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t a4);

// The signal mask of the calling thread's guest code, which runs 64-bit code inside a call of the guest's: false when
// the thread has not run guest code.
bool emu_compat32_guest_sigmask(uint64_t* mask);
// For a new thread that is to run guest code: adds to *mask what such a thread keeps blocked.
void emu_compat32_adopt_guest_sigmask(sigset_t* mask);

// For tests: use arch_prctl instead of wrfsbase to restore the C library's FS base.
void emu_compat32_set_use_fsgsbase(bool use);
// For tests: the calling thread's block, or NULL before it entered guest code.
void* emu_compat32_current_block(void);

#ifdef __cplusplus
}
#endif

#endif // _MLDR_EMU_COMPAT32_H_
