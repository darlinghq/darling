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

// The common entry of the callbacks of emu_hostlib32.c on aarch64 hosts, the counterpart of emu_hostlib32_x86_64.S: a
// host function pointer that calls guest code. Each callback stub loads its index into w17 and jumps here. The
// integer and floating-point argument registers are saved, and
//   struct cb_ret emu_hostlib32_callback(uint32_t index, const uint64_t gp[8], const uint64_t fp[8],
//                                        const uint64_t* stack_args)
// converts and makes the call; its two results come back in x0 and x1, and x1 goes to d0.

	.text
	.p2align 2
	.globl emu_hostlib32_callback_entry
	.hidden emu_hostlib32_callback_entry
	.type emu_hostlib32_callback_entry, %function
emu_hostlib32_callback_entry:
	.cfi_startproc
	hint #34
	stp x29, x30, [sp, #-144]!
	.cfi_def_cfa_offset 144
	.cfi_offset x29, -144
	.cfi_offset x30, -136
	mov x29, sp
	.cfi_def_cfa x29, 144
	stp x0, x1, [sp, #16]
	stp x2, x3, [sp, #32]
	stp x4, x5, [sp, #48]
	stp x6, x7, [sp, #64]
	stp d0, d1, [sp, #80]
	stp d2, d3, [sp, #96]
	stp d4, d5, [sp, #112]
	stp d6, d7, [sp, #128]
	mov w0, w17
	add x1, sp, #16
	add x2, sp, #80
	add x3, sp, #144
	bl emu_hostlib32_callback
	fmov d0, x1
	ldp x29, x30, [sp], #144
	.cfi_def_cfa sp, 0
	.cfi_restore x29
	.cfi_restore x30
	ret
	.cfi_endproc
	.size emu_hostlib32_callback_entry, . - emu_hostlib32_callback_entry

	.section .note.GNU-stack, "", %progbits
