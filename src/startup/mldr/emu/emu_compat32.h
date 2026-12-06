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
//   layer (32-bit structures, mmap below 4 GiB, ia32 signal frames for handlers installed that way).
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
// Signals: the guest installs its handlers with int $0x80, so the kernel delivers them in the i386 ABI, which works
// only while the thread runs guest code. While it runs 64-bit code, those signals are blocked; the mask is switched in
// the 32-bit trampolines of the gate page, before the switch to 64-bit code and after the switch back, so that no
// signal finds the thread in between. Signals a fault raises are never blocked. The C library's own signals (32 and
// 33) are blocked in guest code, where their handlers would find the backend's %fs.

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

// The guest esp of the calling thread's innermost call into mldr (0 outside of one): what a signal that interrupts
// guest code must give back to emu_compat32_resume.
uint32_t emu_compat32_guest_esp(void);

// Goes back into guest code with `regs` from inside a call into mldr, abandoning that call and every host frame below
// the innermost emu_compat32_run or emu_compat32_call; `guest_esp` becomes the thread's emu_compat32_guest_esp again.
// For a routed sigreturn, which resumes the context a signal interrupted.
void emu_compat32_resume(const struct emu_compat32_regs* regs, uint32_t guest_esp) __attribute__((noreturn));

// The guest syscall callback of this backend (emu_compat32_backend.c): the calls of the guest's stubs into mldr, the
// elf_calls entries (emu_elfcalls32.h) and the dlsym'd host functions (emu_dlsym32.h), by the number in state->eax.
// Stores the result in `state` and returns it; -ENOSYS for a number no stub has.
long emu_bridge32_dispatch(struct emu_i386_state* state);

// The signal mask the calling thread's guest code has (the kernel's 64-bit set), while the thread runs 64-bit code
// inside a call of the guest's: false when the thread has not run guest code. In 64-bit code the guest's signals are
// blocked (see emu_compat32_x86_64.S), so the host thread's own mask is not the guest's.
bool emu_compat32_guest_sigmask(uint64_t* mask);
// Makes `mask` the signal mask the calling thread's guest code runs with when it is next entered.
void emu_compat32_set_guest_sigmask(uint64_t mask);
// For a new thread that has not run guest code: makes *mask the mask its guest code starts with, and changes *mask
// to the one its 64-bit code runs with.
void emu_compat32_adopt_guest_sigmask(sigset_t* mask);

// For tests: use arch_prctl instead of wrfsbase to restore the C library's FS base.
void emu_compat32_set_use_fsgsbase(bool use);
// For tests: the calling thread's block, or NULL before it entered guest code.
void* emu_compat32_current_block(void);

#ifdef __cplusplus
}
#endif

#endif // _MLDR_EMU_COMPAT32_H_
