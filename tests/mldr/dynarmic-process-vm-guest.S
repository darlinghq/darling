/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

.text
.globl _start
.p2align 2
_start:
	sub sp, sp, #64
	mov x8, #172             // getpid
	svc #0
	mov x19, x0

	adrp x20, source@PAGE
	add x20, x20, source@PAGEOFF
	adrp x21, destination@PAGE
	add x21, x21, destination@PAGEOFF
	mov x9, #8
	stp x21, x9, [sp]
	add x10, x21, #8
	stp x10, x9, [sp, #16]
	mov x9, #16
	stp x20, x9, [sp, #32]
	mov x22, #1             // nonzero address outside guest memory
	mov x23, #2

	bl read
	cmn x0, #38
	b.eq unsupported
	cmp x0, #16
	b.ne fail
	ldp x9, x10, [x20]
	ldp x11, x12, [x21]
	cmp x9, x11
	b.ne fail
	cmp x10, x12
	b.ne fail

	// Stop at the inaccessible second input and leave the tail unchanged.
	stp xzr, xzr, [x21]
	mov x9, #8
	stp x20, x9, [sp, #32]
	stp x22, x9, [sp, #48]
	mov x22, #2
	bl read
	cmp x0, #8
	b.ne fail
	ldp x9, x10, [x21]
	ldr x11, [x20]
	cmp x9, x11
	b.ne fail
	cbnz x10, fail

	mov x9, #1
	str x9, [sp, #32]
	bl read
	cmn x0, #14
	b.ne fail

	str x20, [sp, #32]
	mov x9, #1
	str x9, [sp]
	bl read
	cmn x0, #14
	b.ne fail

	mov x0, x19
	mov x1, sp
	mov x2, #0
	add x3, sp, #32
	mov x4, #1
	mov x5, #1               // reserved flags
	mov x8, #270
	svc #0
	cmn x0, #22
	b.ne fail

	// process_vm_writev copies from the local vectors to the remote ones.
	stp xzr, xzr, [x21]
	mov x9, #16
	stp x20, x9, [sp]
	stp x21, x9, [sp, #32]
	bl write
	cmp x0, #16
	b.ne fail
	ldp x9, x10, [x20]
	ldp x11, x12, [x21]
	cmp x9, x11
	b.ne fail
	cmp x10, x12
	b.ne fail

	// An inaccessible destination copies nothing.
	mov x9, #1
	str x9, [sp, #32]
	bl write
	cmn x0, #14
	b.ne fail

	mov x0, #61
	b exit_guest

write:
	mov x0, x19
	mov x1, sp
	mov x2, #1
	add x3, sp, #32
	mov x4, #1
	mov x5, #0
	mov x8, #271             // process_vm_writev
	svc #0
	ret

read:
	mov x0, x19
	mov x1, sp
	mov x2, x23
	add x3, sp, #32
	mov x4, x22
	mov x5, #0
	mov x8, #270             // process_vm_readv
	svc #0
	ret

unsupported:
	mov x0, #97
	b exit_guest
fail:
	mov x0, #1
exit_guest:
	mov x8, #93
	svc #0
	brk #0

.data
.p2align 3
source:
	.quad 0x123456789abcdef0, 0x2468013579abcdef
destination:
	.space 16
