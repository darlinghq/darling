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

#ifndef _MLDR_EMU_COMPAT32_INTERNAL_H_
#define _MLDR_EMU_COMPAT32_INTERNAL_H_

// What the parts of the compatibility-mode backend share: the thread block (emu_compat32.c), the mode switches
// (emu_compat32_x86_64.S) and the guest's signals (emu_compat32_signals.c).

#include "emu_compat32.h"
#include "emu_callback_frames.h"
#include <setjmp.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <ucontext.h>
#include <asm/ldt.h>

#define SIGBIT(n) (1ULL << ((n) - 1))
// The C library's own signals (cancellation and set*id), which a guest thread keeps blocked: their 64-bit handlers
// would find the backend's %fs in guest code. Nothing in mldr cancels its threads or calls set*id.
#define LIBC_INTERNAL_SIGNALS (SIGBIT(32) | SIGBIT(33))

// The user segments the Linux x86 GDT always has: __USER32_CS for compatibility mode, __USER_DS (also __USER32_DS).
#define USER32_CS 0x23
#define USER_DS 0x2b

// A guest call into mldr in progress on this thread (emu_compat32_dispatch), innermost first.
struct emu_compat32_call {
	uint64_t* saved_guest_esp;          // where the call's entry keeps the guest_esp it gives back on return
	struct emu_compat32_call* outer;
	uint32_t guest_esp;                 // the guest's esp and ebp at the call
	uint32_t guest_ebp;
};

// A guest callback in progress on this thread (emu_compat32_call), innermost first.
struct emu_compat32_callback {
	struct emu_callback_frame frame;    // first: walked as an emu_callback_frame list
	bool in_call;                       // the callback runs inside a guest call into mldr
	uint64_t host_rsp;                  // the thread's host_rsp when that call was made
	uint32_t call_guest_esp;            // the guest_esp before that call
	struct emu_compat32_call* call_outer;
};

// A thread's block: below 4 GiB, because it is the base of the thread's %fs descriptor. The first members are read by
// the mode switches (emu_compat32_x86_64.S).
struct emu_compat32_thread {
	uint64_t self;              // its own address, read as %fs:0
	uint64_t host_fs;           // the C library's FS base of this thread
	uint64_t host_rsp;          // the host stack of the innermost emu_compat32_enter
	uint32_t guest_esp;         // the guest's esp in the innermost call into mldr, 0 outside of one
	uint16_t block_sel;         // the selector of the thread's %fs descriptor, whose base is this block
	uint16_t pad0;
	uint32_t ret_eax;           // the result of a call into mldr
	uint32_t ret_edx;
	uint8_t ret_x87;            // the result is a double, for ST(0)
	uint8_t pad1[7];
	uint64_t fpu_ret;
	uint64_t held;              // signals blocked while a call into mldr runs, to be delivered in guest code
	uint64_t check;             // ~self: tells this block from the C library's thread control block
	uint8_t call_fp[8];         // far pointer (m16:32) to the call gate
	uint8_t exit_fp[8];         // far pointer to the exit gate
	uint8_t sigreturn_fp[8];    // far pointer to the sigreturn gate
	uint32_t step;              // single-stepping reached the 64-bit gates: the way back into guest code steps on
	uint32_t pad2;

	emu_syscall32_cb_t syscall_cb;
	uint32_t callback_stack_top;
	bool unwind_armed;
	bool keeps_internal_blocked; // a guest thread (emu_compat32_run): LIBC_INTERNAL_SIGNALS stay blocked
	jmp_buf unwind;
	struct user_desc desc;      // for set_thread_area, which reads it below 4 GiB when issued through int $0x80
	struct emu_guest_stack guest_altstack;
	uint64_t host_altstack_sp, host_altstack_size;
	bool own_altstack;          // the host alternate stack is in the block's mapping
	struct emu_compat32_call* calls;
	struct emu_compat32_callback* callbacks;
	void* mapping;
	size_t mapping_size;
};

// Read by emu_compat32_x86_64.S.
extern uint8_t emu_compat32_have_fsgsbase __attribute__((visibility("hidden")));
extern uint16_t emu_compat32_code32_sel __attribute__((visibility("hidden")));
extern uint16_t emu_compat32_data_sel __attribute__((visibility("hidden")));

// The calling thread's block, NULL before it entered guest code.
struct emu_compat32_thread* emu_compat32_thread_block(void) __attribute__((visibility("hidden")));
// The 32-bit return address of a guest signal handler (the sigreturn trampoline of the gate page).
uint32_t emu_compat32_sigreturn_eip(void) __attribute__((visibility("hidden")));
// The gate page and its size (0 before the first thread entered guest code), and the size of the 64-bit code at its
// start.
uint32_t emu_compat32_gate_page(uint32_t* size) __attribute__((visibility("hidden")));
#define EMU_COMPAT32_GATE_CODE64_SIZE 64

// emu_compat32_signals.c: what a new block needs (the host handlers' alternate stack is set by then).
void emu_compat32_signals_thread_init(struct emu_compat32_thread* t) __attribute__((visibility("hidden")));
// Around a fork: the guest's actions do not change meanwhile.
void emu_compat32_signals_fork_lock(void) __attribute__((visibility("hidden")));
void emu_compat32_signals_fork_unlock(bool is_child) __attribute__((visibility("hidden")));
// Called by the signal trampoline (emu_compat32_x86_64.S) with the host C library's %fs; `t` is the block whose %fs
// the interrupted code had, NULL for the C library's.
void emu_compat32_signal_handler(int sig, siginfo_t* info, void* uc, struct emu_compat32_thread* t)
	__attribute__((visibility("hidden")));
// The trampoline itself, which the host's actions name.
void emu_compat32_signal_entry(int sig, siginfo_t* info, void* uc) __attribute__((visibility("hidden")));
void emu_compat32_host_restorer(void) __attribute__((visibility("hidden")));
// A guest handler returned (or called rt_sigreturn's trampoline) with its frame at `guest_esp` - 4.
void emu_compat32_sigreturn(struct emu_compat32_thread* t, uint32_t guest_esp)
	__attribute__((visibility("hidden"), noreturn));
// The 64-bit rt_sigreturn of `uc` (a host ucontext_t, with 8 bytes in front for the return address slot), with %fs set
// to `block_sel` first.
void emu_compat32_sigreturn64(void* uc, uint32_t block_sel) __attribute__((visibility("hidden"), noreturn));

#endif // _MLDR_EMU_COMPAT32_INTERNAL_H_
