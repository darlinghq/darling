#if defined(__aarch64__)
	.text
	.p2align 2
	.globl emu_aapcs64_invoke
	.hidden emu_aapcs64_invoke
	.type emu_aapcs64_invoke, %function
emu_aapcs64_invoke:
	.cfi_startproc
	hint #34
	stp x29, x30, [sp, #-32]!
	str x19, [sp, #16]
	mov x29, sp
	.cfi_def_cfa x29, 32
	.cfi_offset x29, -32
	.cfi_offset x30, -24
	.cfi_offset x19, -16
	mov x19, x0
	mov x9, x1
	mov x10, x2
	cbz x4, .Lload_regs
	lsl x11, x4, #3
	add x11, x11, #15
	bic x11, x11, #15
	sub sp, sp, x11
	mov x12, sp
	mov x13, xzr
.Lcopy_stack:
	ldr x14, [x3, x13, lsl #3]
	str x14, [x12, x13, lsl #3]
	add x13, x13, #1
	cmp x13, x4
	b.lo .Lcopy_stack
.Lload_regs:
	ldp d0, d1, [x10, #0]
	ldp d2, d3, [x10, #16]
	ldp d4, d5, [x10, #32]
	ldp d6, d7, [x10, #48]
	ldp x0, x1, [x9, #0]
	ldp x2, x3, [x9, #16]
	ldp x4, x5, [x9, #32]
	ldp x6, x7, [x9, #48]
	blr x19
	fmov x1, d0
	mov sp, x29
	ldr x19, [sp, #16]
	ldp x29, x30, [sp], #32
	ret
	.cfi_endproc
	.size emu_aapcs64_invoke, . - emu_aapcs64_invoke
#endif
	.section .note.gnu.stack,"",%progbits
