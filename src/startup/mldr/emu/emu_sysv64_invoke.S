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

// struct emu_aapcs64_ret emu_sysv64_invoke(const void* fn, const uint64_t gp_regs[8], const uint64_t fp_regs[8],
//                                          const uint64_t* stack_args, size_t n_stack)
//
// Calls fn with gp_regs[0..5] in rdi, rsi, rdx, rcx, r8, r9, fp_regs[0..7] in xmm0..7 and the stack arguments in
// order, and returns rax and the low 64 bits of xmm0 (the dlsym marshaller of emu_dlsym32.c). %al holds the number of
// vector registers used, as a variadic callee expects; all eight are loaded.

#if defined(__x86_64__)
	.text
	.globl	emu_sysv64_invoke
	.hidden	emu_sysv64_invoke
	.type	emu_sysv64_invoke, @function
emu_sysv64_invoke:
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	pushq	%rbx
	pushq	%r12
	movq	%rdi, %r11		// fn
	movq	%rsi, %r10		// gp
	movq	%rdx, %rbx		// fp

	// the stack arguments, with the stack 16-byte aligned at the call
	movq	%r8, %rax
	shlq	$3, %rax
	subq	%rax, %rsp
	andq	$-16, %rsp
	xorq	%r12, %r12
1:
	cmpq	%r8, %r12
	jae	2f
	movq	(%rcx,%r12,8), %rax
	movq	%rax, (%rsp,%r12,8)
	incq	%r12
	jmp	1b
2:
	movsd	0(%rbx), %xmm0
	movsd	8(%rbx), %xmm1
	movsd	16(%rbx), %xmm2
	movsd	24(%rbx), %xmm3
	movsd	32(%rbx), %xmm4
	movsd	40(%rbx), %xmm5
	movsd	48(%rbx), %xmm6
	movsd	56(%rbx), %xmm7
	movq	0(%r10), %rdi
	movq	8(%r10), %rsi
	movq	16(%r10), %rdx
	movq	24(%r10), %rcx
	movq	32(%r10), %r8
	movq	40(%r10), %r9
	movl	$8, %eax
	call	*%r11
	movq	%xmm0, %rdx
	leaq	-16(%rbp), %rsp
	popq	%r12
	popq	%rbx
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	ret
	.cfi_endproc
	.size	emu_sysv64_invoke, . - emu_sysv64_invoke
#endif

	.section .note.GNU-stack,"",%progbits
