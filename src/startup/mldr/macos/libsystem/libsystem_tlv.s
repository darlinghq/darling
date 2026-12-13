// SPDX-License-Identifier: GPL-3.0-only
// The thread-local thunk: x0 is the descriptor, the result is the variable's address in x0, and every other register survives.
	.text
	.p2align 2
	.globl _tlv_get_addr
_tlv_get_addr:
	sub sp, sp, #544
	stp x29, x30, [sp]
	mov x29, sp
	stp x1, x2, [sp, #16]
	stp x3, x4, [sp, #32]
	stp x5, x6, [sp, #48]
	stp x7, x8, [sp, #64]
	stp x9, x10, [sp, #80]
	stp x11, x12, [sp, #96]
	stp x13, x14, [sp, #112]
	stp x15, x16, [sp, #128]
	str x17, [sp, #144]
	stp q0, q1, [sp, #160]
	stp q2, q3, [sp, #192]
	stp q4, q5, [sp, #224]
	stp q6, q7, [sp, #256]
	stp q16, q17, [sp, #288]
	stp q18, q19, [sp, #320]
	stp q20, q21, [sp, #352]
	stp q22, q23, [sp, #384]
	stp q24, q25, [sp, #416]
	stp q26, q27, [sp, #448]
	stp q28, q29, [sp, #480]
	stp q30, q31, [sp, #512]
	bl _tlv_resolve
	ldp q30, q31, [sp, #512]
	ldp q28, q29, [sp, #480]
	ldp q26, q27, [sp, #448]
	ldp q24, q25, [sp, #416]
	ldp q22, q23, [sp, #384]
	ldp q20, q21, [sp, #352]
	ldp q18, q19, [sp, #320]
	ldp q16, q17, [sp, #288]
	ldp q6, q7, [sp, #256]
	ldp q4, q5, [sp, #224]
	ldp q2, q3, [sp, #192]
	ldp q0, q1, [sp, #160]
	ldr x17, [sp, #144]
	ldp x15, x16, [sp, #128]
	ldp x13, x14, [sp, #112]
	ldp x11, x12, [sp, #96]
	ldp x9, x10, [sp, #80]
	ldp x7, x8, [sp, #64]
	ldp x5, x6, [sp, #48]
	ldp x3, x4, [sp, #32]
	ldp x1, x2, [sp, #16]
	ldp x29, x30, [sp]
	add sp, sp, #544
	ret
