/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "emu_arm64_blocking.h"

#include <errno.h>
#include <stddef.h>
#include <sys/syscall.h>
#include <unistd.h>

static _Thread_local const _Atomic uint64_t* recorded;
static _Thread_local const uint64_t* guest_mask;

void emu_arm64_blocking_adopt(const _Atomic uint64_t* captured, const uint64_t* mask)
{
	recorded = captured;
	guest_mask = mask;
}

#if defined(__x86_64__)
// blocking_call(number, arguments, recorded signals, unblocked signals)
//
// From blocking_call_check up to and including the SYSCALL instruction the call has not happened: a signal recorded
// before the check is seen by it, and the handler sends a later one to blocking_call_restart. When the kernel
// restarts a call, the interrupted context is at the SYSCALL instruction again, so that case is the same one.
long emu_arm64_blocking_call_asm(long number, const long arguments[6], const _Atomic uint64_t* captured,
	uint64_t unblocked) __attribute__((visibility("hidden")));
extern const char emu_arm64_blocking_check[] __attribute__((visibility("hidden")));
extern const char emu_arm64_blocking_done[] __attribute__((visibility("hidden")));
extern const char emu_arm64_blocking_restart[] __attribute__((visibility("hidden")));

__asm__(
	".pushsection .text\n"
	".globl emu_arm64_blocking_call_asm, emu_arm64_blocking_check, emu_arm64_blocking_done, emu_arm64_blocking_restart\n"
	".hidden emu_arm64_blocking_call_asm, emu_arm64_blocking_check, emu_arm64_blocking_done, emu_arm64_blocking_restart\n"
	".type emu_arm64_blocking_call_asm, @function\n"
	"emu_arm64_blocking_call_asm:\n"
	"	.cfi_startproc\n"
	"	movq %rdi, %rax\n"
	"	movq %rdx, %r11\n" // SYSCALL overwrites rcx and r11, which hold no argument
	"	movq (%rsi), %rdi\n"
	"	movq 16(%rsi), %rdx\n"
	"	movq 24(%rsi), %r10\n"
	"	movq 32(%rsi), %r8\n"
	"	movq 40(%rsi), %r9\n"
	"	movq 8(%rsi), %rsi\n"
	"emu_arm64_blocking_check:\n"
	"	testq %rcx, (%r11)\n"
	"	jnz emu_arm64_blocking_restart\n"
	"	syscall\n"
	"emu_arm64_blocking_done:\n"
	"	ret\n"
	"emu_arm64_blocking_restart:\n"
	"	movq $-512, %rax\n"
	"	ret\n"
	"	.cfi_endproc\n"
	"	.size emu_arm64_blocking_call_asm, . - emu_arm64_blocking_call_asm\n"
	".popsection\n");
_Static_assert(EMU_ARM64_RESTART == 512, "the value in the assembly above");

long emu_arm64_blocking_call(long number, long a, long b, long c, long d, long e, long f)
{
	static const _Atomic uint64_t none;
	const long arguments[6] = {a, b, c, d, e, f};
	return emu_arm64_blocking_call_asm(number, arguments, recorded ? recorded : &none,
		guest_mask ? ~*guest_mask : 0);
}

void emu_arm64_blocking_interrupt(ucontext_t* context)
{
	greg_t* const pc = &context->uc_mcontext.gregs[REG_RIP];
	if ((uintptr_t)*pc >= (uintptr_t)emu_arm64_blocking_check && (uintptr_t)*pc < (uintptr_t)emu_arm64_blocking_done)
		*pc = (greg_t)(uintptr_t)emu_arm64_blocking_restart;
}
#else
#error "The ARM64 emulator needs a blocking system call for this host"
#endif
