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

// The mode switches of the compatibility-mode backend (emu_compat32.h), and the entry of the host's signal handlers.
// The offsets below are those of struct emu_compat32_thread (emu_compat32_internal.h), which emu_compat32.c checks with
// static assertions.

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
#define T_HELD          56
#define T_CHECK         64
#define T_CALL_FP       72
#define T_EXIT_FP       80
#define T_SIGRETURN_FP  88
#define T_STEP          96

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

// emu_compat32_enter's frame, at T_HOST_RSP: the registers, the guest esp a return to the exit gate leaves, the
// T_HOST_RSP of the enclosing emu_compat32_enter, a pad word, then the callee-saved registers and the return address.
#define E_REGS     0
#define E_EXIT_ESP 8
#define E_PREV     16

#define ARCH_SET_FS 0x1002
#define SYS_arch_prctl 158
#define SYS_rt_sigreturn 15
#define NR32_rt_sigprocmask 175
#define SIG_UNBLOCK 1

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
	pushq	$0
	pushq	T_HOST_RSP(%rdi)	// the frame of the enclosing entry, if any
	movl	R_ESP(%rsi), %eax
	addl	$4, %eax		// past the return address emu_compat32_call put at esp
	pushq	%rax
	pushq	%rsi
	movq	%rsp, T_HOST_RSP(%rdi)

	// The guest is entered through the enter trampoline of the gate page (emu_compat32_gates32), which pops esi,
	// edx, ecx, ebx, eax and eip from the guest's stack: they go below the guest's esp, where nothing lives.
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

// Reached from the exit gate below 4 GiB, in 64-bit mode, when a guest function emu_compat32_call entered returns.
// %eax and %edx are its result. Its emu_compat32_enter is the one whose frame expects this esp: callbacks nested in it
// that the guest left by a longjmp have their frames skipped.
	.globl	emu_compat32_exit_entry
	.hidden	emu_compat32_exit_entry
	.type	emu_compat32_exit_entry, @function
emu_compat32_exit_entry:
	movl	%esp, %r12d		// the guest's esp (writing a 32-bit register clears the upper half)
	movl	%eax, %r13d
	movl	%edx, %r14d
	movq	%fs:T_SELF, %rbx
	movq	T_HOST_RSP(%rbx), %rsp
1:
	cmpq	E_EXIT_ESP(%rsp), %r12
	je	2f
	movq	E_PREV(%rsp), %rsp
	testq	%rsp, %rsp
	jnz	1b
	ud2				// no callback of this thread returns here
2:
	RESTORE_HOST_FS %rbx
	popq	%rsi
	movl	%r13d, R_EAX(%rsi)
	movl	%r14d, R_EDX(%rsi)
	movl	%r12d, R_ESP(%rsi)
	addq	$8, %rsp
	popq	T_HOST_RSP(%rbx)
	addq	$8, %rsp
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
// and ebp survive the call (ebp because the C code preserves it, and nothing before the C call changes it); eax and
// edx carry the result, and ST(0) does for a floating-point one.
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
	pushq	%rcx			// the guest esp of the enclosing call, if any, given back on return
	movl	%r10d, T_GUEST_ESP(%r11)
	movq	%r11, %rbx
	RESTORE_HOST_FS %rbx

	movq	%rbx, %rdi
	movl	%r12d, %esi
	movl	%r10d, %edx
	movq	%rsp, %rcx
	movl	%ebp, %r8d		// the guest's ebp, for the frame records of callbacks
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

// Reached from the sigreturn gate below 4 GiB, in 64-bit mode, when a guest signal handler returns: the guest's esp
// points past the handler's return address, at its frame + 4. emu_compat32_sigreturn goes back to the interrupted
// context and does not return. Its stack is the host stack below the innermost emu_compat32_enter's frame, which only
// the calls of the guest code that runs now use.
	.globl	emu_compat32_sigreturn_entry
	.hidden	emu_compat32_sigreturn_entry
	.type	emu_compat32_sigreturn_entry, @function
emu_compat32_sigreturn_entry:
	movl	%esp, %r12d
	movq	%fs:T_SELF, %rbx
	movq	T_HOST_RSP(%rbx), %rsp
	andq	$-16, %rsp
	RESTORE_HOST_FS %rbx
	movq	%rbx, %rdi
	movl	%r12d, %esi
	call	emu_compat32_sigreturn
	ud2
	.size	emu_compat32_sigreturn_entry, . - emu_compat32_sigreturn_entry

// void emu_compat32_sigreturn64(void* uc, uint32_t block_sel)
//
// The host's rt_sigreturn of the ucontext at uc (with the slot of a return address in front of it), which goes back
// to guest code: the backend's %fs is loaded first, since the kernel leaves %fs and %gs as they are.
	.globl	emu_compat32_sigreturn64
	.hidden	emu_compat32_sigreturn64
	.type	emu_compat32_sigreturn64, @function
emu_compat32_sigreturn64:
	movl	%esi, %fs
	movq	%rdi, %rsp
	movl	$SYS_rt_sigreturn, %eax
	syscall
	ud2				// the kernel refused the frame
	.size	emu_compat32_sigreturn64, . - emu_compat32_sigreturn64

// void emu_compat32_signal_entry(int sig, siginfo_t* info, void* uc)
//
// The handler mldr gives the kernel for the signals guest code handles. It runs on the thread's alternate signal stack
// with every signal blocked, and with the %fs of the interrupted code: the backend's in guest code (and in the few
// instructions of the mode switches around it), whose block holds the C library's FS base. The two are told apart by
// their first word, which is the address of either, and by T_CHECK, the complement of the block's address, which the
// C library's thread control block does not hold.
	.globl	emu_compat32_signal_entry
	.hidden	emu_compat32_signal_entry
	.type	emu_compat32_signal_entry, @function
emu_compat32_signal_entry:
	.cfi_startproc
	movq	%fs:T_SELF, %rax
	movq	%fs:T_CHECK, %rcx
	notq	%rcx
	cmpq	%rax, %rcx
	je	1f
	xorl	%ecx, %ecx
	jmp	emu_compat32_signal_handler
1:
	pushq	%rbx
	.cfi_adjust_cfa_offset 8
	movq	%rax, %rbx
	pushq	%rdi
	.cfi_adjust_cfa_offset 8
	pushq	%rsi
	.cfi_adjust_cfa_offset 8
	pushq	%rdx
	.cfi_adjust_cfa_offset 8
	RESTORE_HOST_FS %rbx
	popq	%rdx
	.cfi_adjust_cfa_offset -8
	popq	%rsi
	.cfi_adjust_cfa_offset -8
	popq	%rdi
	.cfi_adjust_cfa_offset -8
	movq	%rbx, %rcx
	call	emu_compat32_signal_handler
	movzwl	T_BLOCK_SEL(%rbx), %eax
	movl	%eax, %fs
	popq	%rbx
	.cfi_adjust_cfa_offset -8
	ret
	.cfi_endproc
	.size	emu_compat32_signal_entry, . - emu_compat32_signal_entry

// The restorer of the host's actions.
	.globl	emu_compat32_host_restorer
	.hidden	emu_compat32_host_restorer
	.type	emu_compat32_host_restorer, @function
emu_compat32_host_restorer:
	movl	$SYS_rt_sigreturn, %eax
	syscall
	ud2
	.size	emu_compat32_host_restorer, . - emu_compat32_host_restorer


// The 32-bit code of the gate page, copied there by emu_compat32.c (position-independent: what it needs is in the
// thread's block, at %fs). No signal mask changes on the way between guest code and 64-bit code: a signal for guest
// code that arrives while the thread runs 64-bit code is blocked there and kept in T_HELD (emu_compat32_signals.c),
// and the way back into guest code unblocks it, which the kernel then delivers in guest code. The usual way checks
// T_HELD and makes no syscall.
	.section .rodata
	.globl	emu_compat32_gates32
	.hidden	emu_compat32_gates32
	.globl	emu_compat32_gates32_call
	.hidden	emu_compat32_gates32_call
	.globl	emu_compat32_gates32_enter
	.hidden	emu_compat32_gates32_enter
	.globl	emu_compat32_gates32_return
	.hidden	emu_compat32_gates32_return
	.globl	emu_compat32_gates32_sigreturn
	.hidden	emu_compat32_gates32_sigreturn
	.globl	emu_compat32_gates32_end
	.hidden	emu_compat32_gates32_end
	.code32
emu_compat32_gates32:

// A guest stub's call into mldr (the stub: movl $nr, %eax; call *<this>; ret). The result is in eax and edx (and
// ST(0)); ebx, esi, edi and ebp are kept.
emu_compat32_gates32_call:
	lcall	*%fs:T_CALL_FP
	cmpl	$0, %fs:T_HELD
	jne	1f
	cmpl	$0, %fs:T_HELD + 4
	jne	1f
	cmpl	$0, %fs:T_STEP
	jne	.Lgates32_step_ret
	ret
1:
	pushl	%eax
	pushl	%edx
	pushl	%ecx
	pushl	%ebx
	pushl	%esi
	call	9f
	popl	%esi
	popl	%ebx
	popl	%ecx
	popl	%edx
	popl	%eax
	cmpl	$0, %fs:T_STEP
	jne	.Lgates32_step_ret
	ret

// Entry into guest code (emu_compat32_enter): the stack holds esi, edx, ecx, ebx, eax and eip.
emu_compat32_gates32_enter:
	cmpl	$0, %fs:T_HELD
	jne	1f
	cmpl	$0, %fs:T_HELD + 4
	jne	1f
2:
	popl	%esi
	popl	%edx
	popl	%ecx
	popl	%ebx
	popl	%eax
	cmpl	$0, %fs:T_STEP
	jne	.Lgates32_step_ret
	ret
1:
	call	9f
	jmp	2b

// Single-stepping reached the 64-bit gates, which then went on without the trap flag (emu_compat32_signals.c): it is
// set again for the return into guest code, whose first instruction there is the next step, as after a syscall.
.Lgates32_step_ret:
	movl	$0, %fs:T_STEP
	pushfl
	orl	$0x100, (%esp)
	popfl
	ret

// The return address of a guest function emu_compat32_call called: eax and edx are its result.
emu_compat32_gates32_return:
	ljmp	*%fs:T_EXIT_FP

// The return address of a guest signal handler (rt_sigreturn): esp is the handler's frame + 4.
emu_compat32_gates32_sigreturn:
	ljmp	*%fs:T_SIGRETURN_FP

// Unblocks the signals T_HELD holds, which the kernel delivers right after the syscall: their handlers find the
// thread in guest code. The set goes on the stack, so that a handler that runs here, and calls into mldr, may use
// T_HELD again. Clobbers eax, ebx, ecx, edx and esi.
9:
	pushl	%fs:T_HELD + 4
	pushl	%fs:T_HELD
	movl	$0, %fs:T_HELD
	movl	$0, %fs:T_HELD + 4
	movl	%esp, %ecx
	xorl	%edx, %edx
	movl	$SIG_UNBLOCK, %ebx
	movl	$8, %esi
	movl	$NR32_rt_sigprocmask, %eax
	int	$0x80
	addl	$8, %esp
	ret
emu_compat32_gates32_end:
	.code64

#endif

	.section .note.GNU-stack,"",%progbits
