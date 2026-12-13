// SPDX-License-Identifier: GPL-3.0-only
// regs_check(): calls the thread-local thunk of t_init with sentinels in x1-x15, x17 and q0-q7, q16-q31; returns the number of registers that changed.
	.text
	.p2align 2
	.globl _regs_check
_regs_check:
	stp x29, x30, [sp, #-48]!
	mov x29, sp
	stp x19, x20, [sp, #16]
	stp x21, x22, [sp, #32]
	adrp x0, _t_init@TLVPPAGE
	ldr x0, [x0, _t_init@TLVPPAGEOFF]
	ldr x16, [x0]
	.irp n, 1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,17
	movz x\n, #(0x1100 + \n)
	movk x\n, #0x7e57, lsl #16
	.endr
	.irp n, 0,1,2,3,4,5,6,7,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31
	movi v\n\().16b, #(0x40 + \n)
	.endr
	blr x16
	mov x19, #0
	.irp n, 1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,17
	movz x20, #(0x1100 + \n)
	movk x20, #0x7e57, lsl #16
	cmp x\n, x20
	cinc x19, x19, ne
	.endr
	.irp n, 0,1,2,3,4,5,6,7,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31
	movi v8.16b, #(0x40 + \n)
	cmeq v9.16b, v\n\().16b, v8.16b
	uminv b9, v9.16b
	umov w20, v9.b[0]
	cmp w20, #255
	cinc x19, x19, ne
	.endr
	mov x0, x19
	ldp x19, x20, [sp, #16]
	ldp x21, x22, [sp, #32]
	ldp x29, x30, [sp], #48
	ret
