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

// The common entry of the callbacks of emu_hostlib32.c: a host function pointer that calls i386 code. Each callback
// stub loads its index into %r10d and jumps here. The integer and vector argument registers are saved, and
//   struct cb_ret emu_hostlib32_callback(uint32_t index, const uint64_t gp[6], const uint64_t fp[8],
//                                        const uint64_t* stack_args)
// converts and makes the call; its two results come back in %rax and %rdx, and %rdx goes to %xmm0.

	.text
	.globl emu_hostlib32_callback_entry
	.hidden emu_hostlib32_callback_entry
	.type emu_hostlib32_callback_entry, @function
emu_hostlib32_callback_entry:
	.cfi_startproc
	pushq %rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq %rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq $112, %rsp
	movq %rdi, 0(%rsp)
	movq %rsi, 8(%rsp)
	movq %rdx, 16(%rsp)
	movq %rcx, 24(%rsp)
	movq %r8, 32(%rsp)
	movq %r9, 40(%rsp)
	movq %xmm0, 48(%rsp)
	movq %xmm1, 56(%rsp)
	movq %xmm2, 64(%rsp)
	movq %xmm3, 72(%rsp)
	movq %xmm4, 80(%rsp)
	movq %xmm5, 88(%rsp)
	movq %xmm6, 96(%rsp)
	movq %xmm7, 104(%rsp)
	movl %r10d, %edi
	movq %rsp, %rsi
	leaq 48(%rsp), %rdx
	leaq 16(%rbp), %rcx
	call emu_hostlib32_callback
	movq %rdx, %xmm0
	leave
	.cfi_def_cfa %rsp, 8
	ret
	.cfi_endproc
	.size emu_hostlib32_callback_entry, .-emu_hostlib32_callback_entry

	.section .note.GNU-stack, "", @progbits
