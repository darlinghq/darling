// SPDX-License-Identifier: GPL-3.0-only
// setjmp/longjmp for arm64 Darwin. jmp_buf (192 bytes) holds x19-x28, fp, lr, sp, d8-d15 (168 bytes). The signal mask is not saved:
// nothing here installs handlers (the _ and sig variants are the same code).
.text
.macro SETJMP name
.globl \name
.p2align 2
\name:
	stp x19, x20, [x0]
	stp x21, x22, [x0, #16]
	stp x23, x24, [x0, #32]
	stp x25, x26, [x0, #48]
	stp x27, x28, [x0, #64]
	stp x29, x30, [x0, #80]
	mov x2, sp
	str x2, [x0, #96]
	stp d8, d9, [x0, #104]
	stp d10, d11, [x0, #120]
	stp d12, d13, [x0, #136]
	stp d14, d15, [x0, #152]
	mov x0, #0
	ret
.endm
.macro LONGJMP name
.globl \name
.p2align 2
\name:
	ldp x19, x20, [x0]
	ldp x21, x22, [x0, #16]
	ldp x23, x24, [x0, #32]
	ldp x25, x26, [x0, #48]
	ldp x27, x28, [x0, #64]
	ldp x29, x30, [x0, #80]
	ldr x2, [x0, #96]
	mov sp, x2
	ldp d8, d9, [x0, #104]
	ldp d10, d11, [x0, #120]
	ldp d12, d13, [x0, #136]
	ldp d14, d15, [x0, #152]
	cmp w1, #0
	csinc w0, w1, wzr, ne // value 0 returns 1
	ret
.endm
SETJMP _setjmp
SETJMP __setjmp
SETJMP _sigsetjmp
LONGJMP _longjmp
LONGJMP __longjmp
LONGJMP _siglongjmp
