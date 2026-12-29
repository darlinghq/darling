/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

// The two directions of a call between ARM64 guest code and an x86_64 host library (emu_arm64_hostcall.c), on the
// register frame of emu_arm64_hostcall.h:
//
//   struct emu_arm64_sysv_frame {
//       uint64_t gp[6];             //   0: rdi, rsi, rdx, rcx, r8, r9
//       uint64_t fp[8];             //  48: xmm0-xmm7 (low 64 bits)
//       const uint64_t* stack;      // 112: the stack arguments
//       uint64_t nstack;            // 120: their number of eightbytes
//       uint64_t rax, rdx;          // 128: the results
//       uint64_t xmm0, xmm1;        // 144
//   };

#if defined(__x86_64__)
	.text

// void emu_arm64_sysv_call(const void* fn, struct emu_arm64_sysv_frame* frame)
// Calls fn with the frame's arguments, the stack 16-byte aligned at the call, and stores what it returns in the
// frame. %al is 8, an upper bound on the vector registers used, for a variadic callee.
	.globl	emu_arm64_sysv_call
	.hidden	emu_arm64_sysv_call
	.type	emu_arm64_sysv_call, @function
emu_arm64_sysv_call:
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	pushq	%rbx
	pushq	%r12
	movq	%rdi, %r11
	movq	%rsi, %rbx

	movq	120(%rbx), %rcx
	movq	112(%rbx), %rsi
	movq	%rcx, %rax
	shlq	$3, %rax
	subq	%rax, %rsp
	andq	$-16, %rsp
	xorq	%r12, %r12
1:
	cmpq	%rcx, %r12
	jae	2f
	movq	(%rsi,%r12,8), %rax
	movq	%rax, (%rsp,%r12,8)
	incq	%r12
	jmp	1b
2:
	movsd	48(%rbx), %xmm0
	movsd	56(%rbx), %xmm1
	movsd	64(%rbx), %xmm2
	movsd	72(%rbx), %xmm3
	movsd	80(%rbx), %xmm4
	movsd	88(%rbx), %xmm5
	movsd	96(%rbx), %xmm6
	movsd	104(%rbx), %xmm7
	movq	0(%rbx), %rdi
	movq	8(%rbx), %rsi
	movq	16(%rbx), %rdx
	movq	24(%rbx), %rcx
	movq	32(%rbx), %r8
	movq	40(%rbx), %r9
	movl	$8, %eax
	call	*%r11
	movq	%rax, 128(%rbx)
	movq	%rdx, 136(%rbx)
	movq	%xmm0, 144(%rbx)
	movq	%xmm1, 152(%rbx)
	leaq	-16(%rbp), %rsp
	popq	%r12
	popq	%rbx
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	ret
	.cfi_endproc
	.size	emu_arm64_sysv_call, . - emu_arm64_sysv_call

// The common entry of the host function pointers that call guest functions: each one loads its callback into %r10
// and jumps here. The argument registers go into a frame, and
//   void emu_arm64_callback_dispatch(void* callback, struct emu_arm64_sysv_frame* frame)
// runs the guest function and leaves the results in the frame.
	.globl	emu_arm64_callback_entry
	.hidden	emu_arm64_callback_entry
	.type	emu_arm64_callback_entry, @function
emu_arm64_callback_entry:
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$160, %rsp
	movq	%rdi, 0(%rsp)
	movq	%rsi, 8(%rsp)
	movq	%rdx, 16(%rsp)
	movq	%rcx, 24(%rsp)
	movq	%r8, 32(%rsp)
	movq	%r9, 40(%rsp)
	movq	%xmm0, 48(%rsp)
	movq	%xmm1, 56(%rsp)
	movq	%xmm2, 64(%rsp)
	movq	%xmm3, 72(%rsp)
	movq	%xmm4, 80(%rsp)
	movq	%xmm5, 88(%rsp)
	movq	%xmm6, 96(%rsp)
	movq	%xmm7, 104(%rsp)
	leaq	16(%rbp), %rax
	movq	%rax, 112(%rsp)
	movq	$0, 120(%rsp)
	movq	%r10, %rdi
	movq	%rsp, %rsi
	call	emu_arm64_callback_dispatch
	movq	128(%rsp), %rax
	movq	136(%rsp), %rdx
	movq	144(%rsp), %xmm0
	movq	152(%rsp), %xmm1
	leave
	.cfi_def_cfa %rsp, 8
	ret
	.cfi_endproc
	.size	emu_arm64_callback_entry, . - emu_arm64_callback_entry
#endif

	.section .note.GNU-stack,"",%progbits
