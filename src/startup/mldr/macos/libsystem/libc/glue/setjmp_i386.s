// SPDX-License-Identifier: GPL-3.0-only
// setjmp/longjmp for i386 Darwin. jmp_buf holds ebx, esi, edi, ebp, caller esp, return eip (24 bytes).
// The signal mask is not saved: nothing here installs handlers (the _ and sig variants are the same code).
.text
.macro SETJMP name
.globl \name
.p2align 4
\name:
	movl 4(%esp), %eax
	movl %ebx, 0(%eax)
	movl %esi, 4(%eax)
	movl %edi, 8(%eax)
	movl %ebp, 12(%eax)
	leal 4(%esp), %ecx
	movl %ecx, 16(%eax)
	movl 0(%esp), %ecx
	movl %ecx, 20(%eax)
	xorl %eax, %eax
	ret
.endm
.macro LONGJMP name
.globl \name
.p2align 4
\name:
	movl 4(%esp), %edx
	movl 8(%esp), %eax
	testl %eax, %eax
	jnz 1f
	incl %eax // value 0 returns 1
1:
	movl 0(%edx), %ebx
	movl 4(%edx), %esi
	movl 8(%edx), %edi
	movl 12(%edx), %ebp
	movl 16(%edx), %esp
	jmp *20(%edx)
.endm
SETJMP _setjmp
SETJMP __setjmp
SETJMP _sigsetjmp
LONGJMP _longjmp
LONGJMP __longjmp
LONGJMP _siglongjmp
