// SPDX-License-Identifier: GPL-3.0-only
// setjmp/longjmp for x86_64 Darwin. jmp_buf holds rbx, rbp, r12-r15, caller rsp, return rip (64 bytes).
// The signal mask is not saved: nothing here installs handlers (the _ and sig variants are the same code).
.text
.macro SETJMP name
.globl \name
.p2align 4
\name:
	movq %rbx, 0(%rdi)
	movq %rbp, 8(%rdi)
	movq %r12, 16(%rdi)
	movq %r13, 24(%rdi)
	movq %r14, 32(%rdi)
	movq %r15, 40(%rdi)
	leaq 8(%rsp), %rcx
	movq %rcx, 48(%rdi)
	movq 0(%rsp), %rcx
	movq %rcx, 56(%rdi)
	xorl %eax, %eax
	ret
.endm
.macro LONGJMP name
.globl \name
.p2align 4
\name:
	movl %esi, %eax
	testl %eax, %eax
	jnz 1f
	incl %eax // value 0 returns 1
1:
	movq 0(%rdi), %rbx
	movq 8(%rdi), %rbp
	movq 16(%rdi), %r12
	movq 24(%rdi), %r13
	movq 32(%rdi), %r14
	movq 40(%rdi), %r15
	movq 48(%rdi), %rsp
	jmp *56(%rdi)
.endm
SETJMP _setjmp
SETJMP __setjmp
SETJMP _sigsetjmp
LONGJMP _longjmp
LONGJMP __longjmp
LONGJMP _siglongjmp
