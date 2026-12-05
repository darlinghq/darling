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

// The mode switches of the compatibility-mode backend (emu_compat32.h). The offsets below are those of struct
// emu_compat32_thread in emu_compat32.c, which checks them with static assertions.

#if defined(__x86_64__)

#define T_SELF          0
#define T_HOST_FS       8
#define T_HOST_RSP      16
#define T_GUEST_ESP     24
#define T_GUEST_FS      28
#define T_RET_EAX       32
#define T_RET_EDX       36
#define T_RET_X87       40
#define T_FPU_RET       48

#define R_EAX    0
#define R_EBX    4
#define R_ECX    8
#define R_EDX    12
#define R_ESI    16
#define R_EDI    20
#define R_EBP    24
#define R_ESP    28
#define R_EIP    32
#define R_EFLAGS 36

#define ARCH_SET_FS 0x1002
#define SYS_arch_prctl 158

	.text

// Gives the C library its FS base back. \t holds the thread block; clobbers %rax, %rcx, %rdx, %rdi, %rsi, %r11.
.macro RESTORE_HOST_FS t
	cmpb	$0, emu_compat32_have_fsgsbase(%rip)
	je	1f
	movq	T_HOST_FS(\t), %rax
	wrfsbase %rax
	jmp	2f
1:
	movq	T_HOST_FS(\t), %rsi
	movl	$ARCH_SET_FS, %edi
	movl	$SYS_arch_prctl, %eax
	syscall
2:
.endm

// int emu_compat32_enter(struct emu_compat32_thread* t, struct emu_compat32_regs* regs)
//
// Enters guest code with the registers in *regs. Returns 0 when the guest jumps to the exit gate (a guest function
// called by emu_compat32_call returning), with eax, edx and esp of that moment stored in *regs.
	.globl	emu_compat32_enter
	.hidden	emu_compat32_enter
	.type	emu_compat32_enter, @function
emu_compat32_enter:
	.cfi_startproc
	pushq	%rbp
	pushq	%rbx
	pushq	%r12
	pushq	%r13
	pushq	%r14
	pushq	%r15
	pushq	T_HOST_RSP(%rdi)	// the frame of the enclosing entry, if any
	pushq	%rsi
	movq	%rsp, T_HOST_RSP(%rdi)
	// fall through

// void emu_compat32_resume_regs(struct emu_compat32_thread* t, const struct emu_compat32_regs* regs)
//
// Enters guest code with the registers in *regs without a frame to come back to: the caller's frames are abandoned
// (a routed sigreturn, which goes back to where a signal interrupted the guest).
	.globl	emu_compat32_resume_regs
	.hidden	emu_compat32_resume_regs
emu_compat32_resume_regs:
	// the iretq frame: ss, esp, eflags, cs, eip
	movzwl	emu_compat32_data_sel(%rip), %eax
	pushq	%rax
	movl	R_ESP(%rsi), %eax
	pushq	%rax
	movl	R_EFLAGS(%rsi), %eax
	andl	$0x0cd5, %eax		// CF PF AF ZF SF DF OF
	orl	$0x0202, %eax		// IF and the always-set bit
	pushq	%rax
	movzwl	emu_compat32_code32_sel(%rip), %eax
	pushq	%rax
	movl	R_EIP(%rsi), %eax
	pushq	%rax

	movzwl	emu_compat32_data_sel(%rip), %eax
	movl	%eax, %ds
	movl	%eax, %es
	// from here on the C library's FS base is gone
	movzwl	T_GUEST_FS(%rdi), %eax
	movl	%eax, %fs

	movl	R_EBX(%rsi), %ebx
	movl	R_ECX(%rsi), %ecx
	movl	R_EDX(%rsi), %edx
	movl	R_EDI(%rsi), %edi
	movl	R_EBP(%rsi), %ebp
	movl	R_EAX(%rsi), %eax
	movl	R_ESI(%rsi), %esi
	iretq
	.cfi_endproc
	.size	emu_compat32_enter, . - emu_compat32_enter

// Reached from the exit gate below 4 GiB, in 64-bit mode, when the guest function emu_compat32_call entered returns.
// %eax and %edx are its result.
	.globl	emu_compat32_exit_entry
	.hidden	emu_compat32_exit_entry
	.type	emu_compat32_exit_entry, @function
emu_compat32_exit_entry:
	movl	%esp, %r12d		// the guest's esp (writing a 32-bit register clears the upper half)
	movl	%eax, %r13d
	movl	%edx, %r14d
	movq	%gs:T_SELF, %rbx
	movw	%fs, %cx
	movw	%cx, T_GUEST_FS(%rbx)
	movq	T_HOST_RSP(%rbx), %rsp
	RESTORE_HOST_FS %rbx
	popq	%rsi
	movl	%r13d, R_EAX(%rsi)
	movl	%r14d, R_EDX(%rsi)
	movl	%r12d, R_ESP(%rsi)
	popq	T_HOST_RSP(%rbx)
	popq	%r15
	popq	%r14
	popq	%r13
	popq	%r12
	popq	%rbx
	popq	%rbp
	xorl	%eax, %eax
	ret
	.size	emu_compat32_exit_entry, . - emu_compat32_exit_entry

// Reached from the call gate below 4 GiB, in 64-bit mode, when a guest stub made its far call: %eax is the call
// number, and the guest's stack holds the far return address (eip, cs), the stub's return address and the
// arguments. The guest's esi, edi, ebx and ebp survive the call (ebp because the C code preserves it); eax and edx
// carry the result, and ST(0) does for a floating-point one.
	.globl	emu_compat32_call_entry
	.hidden	emu_compat32_call_entry
	.type	emu_compat32_call_entry, @function
emu_compat32_call_entry:
	movl	%esp, %esp		// clear the upper half
	movq	%rsp, %r10
	movl	%eax, %r12d
	movq	%gs:T_SELF, %r11
	movw	%fs, %cx
	movw	%cx, T_GUEST_FS(%r11)
	movq	T_HOST_RSP(%r11), %rsp
	// T_HOST_RSP is 8 modulo 16 (emu_compat32_enter's frame), so after these five the stack is aligned for the call
	pushq	%r10			// the guest's esp
	pushq	%rsi
	pushq	%rdi
	pushq	%rbx
	movl	T_GUEST_ESP(%r11), %ecx
	pushq	%rcx			// the guest esp of the enclosing call, if any
	movl	%r10d, T_GUEST_ESP(%r11)
	movq	%r11, %rbx
	RESTORE_HOST_FS %rbx

	movq	%rbx, %rdi
	movl	%r12d, %esi
	movl	%r10d, %edx
	call	emu_compat32_dispatch

	movq	%gs:T_SELF, %r11
	popq	%rcx
	movl	%ecx, T_GUEST_ESP(%r11)
	popq	%rbx
	popq	%rdi
	popq	%rsi
	popq	%r10
	cmpb	$0, T_RET_X87(%r11)
	je	1f
	fldl	T_FPU_RET(%r11)
1:
	movl	T_RET_EAX(%r11), %eax
	movl	T_RET_EDX(%r11), %edx
	movzwl	T_GUEST_FS(%r11), %ecx
	movq	%r10, %rsp
	movl	%ecx, %fs
	lretl
	.size	emu_compat32_call_entry, . - emu_compat32_call_entry

#endif

	.section .note.GNU-stack,"",%progbits
