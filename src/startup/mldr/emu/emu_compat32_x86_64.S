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
#define T_BLOCK_SEL     28
#define T_RET_EAX       32
#define T_RET_EDX       36
#define T_RET_X87       40
#define T_FPU_RET       48
#define T_GUEST_MASK    56
#define T_HOST_SET      64
#define T_CALL_FP       72
#define T_EXIT_FP       80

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
#define NR32_rt_sigprocmask 175
#define SIG_BLOCK 0
#define SIG_SETMASK 2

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
	// The guest is entered through the enter trampoline of the gate page (emu_compat32_gates32), which gives the
	// guest its signal mask in 32-bit code and then pops esi, edx, ecx, ebx, eax and eip from the guest's stack:
	// they go below the guest's esp, where nothing lives.
	movl	R_ESP(%rsi), %r8d
	subl	$24, %r8d
	movl	R_ESI(%rsi), %eax
	movl	%eax, 0(%r8)
	movl	R_EDX(%rsi), %eax
	movl	%eax, 4(%r8)
	movl	R_ECX(%rsi), %eax
	movl	%eax, 8(%r8)
	movl	R_EBX(%rsi), %eax
	movl	%eax, 12(%r8)
	movl	R_EAX(%rsi), %eax
	movl	%eax, 16(%r8)
	movl	R_EIP(%rsi), %eax
	movl	%eax, 20(%r8)

	// the iretq frame: ss, esp, eflags, cs, eip
	movzwl	emu_compat32_data_sel(%rip), %eax
	pushq	%rax
	pushq	%r8
	movl	R_EFLAGS(%rsi), %eax
	andl	$0x0cd5, %eax		// CF PF AF ZF SF DF OF
	orl	$0x0202, %eax		// IF and the always-set bit
	pushq	%rax
	movzwl	emu_compat32_code32_sel(%rip), %eax
	pushq	%rax
	movl	emu_compat32_enter_eip(%rip), %eax
	pushq	%rax

	movzwl	emu_compat32_data_sel(%rip), %eax
	movl	%eax, %ds
	movl	%eax, %es
	// %fs is the backend's in guest code: its base is the thread's block. From here on the C library's FS base is gone.
	movzwl	T_BLOCK_SEL(%rdi), %eax
	movl	%eax, %fs

	movl	R_EDI(%rsi), %edi
	movl	R_EBP(%rsi), %ebp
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
	movq	%fs:T_SELF, %rbx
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

// Reached from the call gate below 4 GiB, in 64-bit mode, when the call trampoline (emu_compat32_gates32) made its far
// call for a guest stub: %eax is the call number, and the guest's stack holds the far return address (eip, cs), the
// trampoline's return address into the stub, the stub's return address and the arguments. The guest's esi, edi, ebx
// and ebp survive the call (ebp because the C code preserves it); eax and edx carry the result, and ST(0) does for a
// floating-point one.
	.globl	emu_compat32_call_entry
	.hidden	emu_compat32_call_entry
	.type	emu_compat32_call_entry, @function
emu_compat32_call_entry:
	movl	%esp, %esp		// clear the upper half
	movq	%rsp, %r10
	movl	%eax, %r12d
	movq	%fs:T_SELF, %r11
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

	movq	%rbx, %r11		// the block (%rbx survives the call)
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
	movzwl	T_BLOCK_SEL(%r11), %ecx
	movq	%r10, %rsp
	movl	%ecx, %fs		// the backend's %fs again, for guest code
	lretl
	.size	emu_compat32_call_entry, . - emu_compat32_call_entry


// The 32-bit code of the gate page, copied there by emu_compat32.c (position-independent: what it needs is in the
// thread's block, at %fs:T_SELF). The guest's signals are blocked while its thread runs 64-bit code: the kernel
// would deliver them in the guest's ABI, on the host's stack. The switch of the mask happens here, in 32-bit code, so
// that no guest signal arrives after the switch to 64-bit code or before the switch back. T_GUEST_MASK keeps the
// guest's mask meanwhile; T_HOST_SET is what is blocked in 64-bit code.
	.section .rodata
	.globl	emu_compat32_gates32
	.hidden	emu_compat32_gates32
	.globl	emu_compat32_gates32_call
	.hidden	emu_compat32_gates32_call
	.globl	emu_compat32_gates32_enter
	.hidden	emu_compat32_gates32_enter
	.globl	emu_compat32_gates32_return
	.hidden	emu_compat32_gates32_return
	.globl	emu_compat32_gates32_end
	.hidden	emu_compat32_gates32_end
	.code32
emu_compat32_gates32:

// A guest stub's call into mldr (the stub: movl $nr, %eax; call *<this>; ret). eax, ecx and edx are the stub's to
// clobber; ebx and esi are kept.
emu_compat32_gates32_call:
	pushl	%ebx
	pushl	%esi
	pushl	%eax
	movl	%fs:T_SELF, %edx
	leal	T_GUEST_MASK(%edx), %edx
	movl	%fs:T_SELF, %ecx
	leal	T_HOST_SET(%ecx), %ecx
	movl	$SIG_BLOCK, %ebx
	movl	$8, %esi
	movl	$NR32_rt_sigprocmask, %eax
	int	$0x80
	popl	%eax
	popl	%esi
	popl	%ebx
	lcall	*%fs:T_CALL_FP
	// the result is in eax and edx (and ST(0)); the values the unblocking needs are popped only after it, so that
	// a signal that arrives right after it finds them above its frame
	pushl	%ebx
	pushl	%esi
	pushl	%eax
	pushl	%edx
	movl	%fs:T_SELF, %ecx
	leal	T_GUEST_MASK(%ecx), %ecx
	movl	$0, %edx
	movl	$SIG_SETMASK, %ebx
	movl	$8, %esi
	movl	$NR32_rt_sigprocmask, %eax
	int	$0x80
	popl	%edx
	popl	%eax
	popl	%esi
	popl	%ebx
	ret

// Entry into guest code (emu_compat32_resume_regs): the stack holds esi, edx, ecx, ebx, eax and eip. Flags are the
// guest's and stay so (mov and lea leave them alone).
emu_compat32_gates32_enter:
	movl	%fs:T_SELF, %ecx
	leal	T_GUEST_MASK(%ecx), %ecx
	movl	$0, %edx
	movl	$SIG_SETMASK, %ebx
	movl	$8, %esi
	movl	$NR32_rt_sigprocmask, %eax
	int	$0x80
	popl	%esi
	popl	%edx
	popl	%ecx
	popl	%ebx
	popl	%eax
	ret

// The return address of a guest function emu_compat32_call called: eax and edx are its result. The guest's ebx and
// esi are not needed any more.
emu_compat32_gates32_return:
	pushl	%eax
	pushl	%edx
	movl	%fs:T_SELF, %edx
	leal	T_GUEST_MASK(%edx), %edx
	movl	%fs:T_SELF, %ecx
	leal	T_HOST_SET(%ecx), %ecx
	movl	$SIG_BLOCK, %ebx
	movl	$8, %esi
	movl	$NR32_rt_sigprocmask, %eax
	int	$0x80
	popl	%edx
	popl	%eax
	ljmp	*%fs:T_EXIT_FP
emu_compat32_gates32_end:
	.code64

#endif

	.section .note.GNU-stack,"",%progbits
