// SPDX-License-Identifier: GPL-3.0-only
// regs_check(): calls the thread-local thunk of t_init with sentinels in x1-x15, x17 and all 128 bits of v0-v31, x16 holding the thunk;
// returns how many registers changed.
	.text
	.p2align 2
	.globl _regs_check
_regs_check:
	stp x29, x30, [sp, #-64]!
	mov x29, sp
	stp x19, x20, [sp, #16]
	stp x21, x22, [sp, #32]
	sub sp, sp, #512
	mov x21, sp
	adrp x0, _t_init@TLVPPAGE
	ldr x0, [x0, _t_init@TLVPPAGEOFF]
	ldr x16, [x0]
	mov x22, x16
	.irp n, 1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,17
	movz x\n, #(0x1100 + \n)
	movk x\n, #0x7e57, lsl #16
	.endr
	.irp n, 0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31
	movi v\n\().16b, #(0x40 + \n)
	.endr
	blr x16
	.irp n, 0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31
	str q\n, [x21, #(16 * \n)]
	.endr
	mov x19, #0
	cmp x16, x22
	cinc x19, x19, ne
	.irp n, 1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,17
	movz x20, #(0x1100 + \n)
	movk x20, #0x7e57, lsl #16
	cmp x\n, x20
	cinc x19, x19, ne
	.endr
	mov x1, #0
1:	lsr x2, x1, #4
	add w2, w2, #0x40
	ldrb w3, [x21, x1]
	cmp w3, w2
	cinc x19, x19, ne
	add x1, x1, #1
	cmp x1, #512
	b.lo 1b
	mov x0, x19
	add sp, sp, #512
	ldp x19, x20, [sp, #16]
	ldp x21, x22, [sp, #32]
	ldp x29, x30, [sp], #64
	ret
