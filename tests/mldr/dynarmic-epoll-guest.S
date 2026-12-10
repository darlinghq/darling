/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

.text
.globl _start
.p2align 2
_start:
	mov x0, #0
	mov x8, #20              // epoll_create1
	svc #0
	tbnz x0, #63, fail
	mov x19, x0

	mov x0, #1
	mov x1, #0
	mov x8, #19              // eventfd2: initially readable
	svc #0
	tbnz x0, #63, fail
	mov x20, x0

	mov x0, x19
	mov x1, #1               // EPOLL_CTL_ADD
	mov x2, x20
	mov x3, #1               // unmapped guest address
	mov x8, #21              // epoll_ctl
	svc #0
	cmn x0, #14
	b.ne fail

	mov x0, x19
	adrp x1, ready@PAGE
	add x1, x1, ready@PAGEOFF
	mov x2, #2
	mov x3, #0
	adrp x4, signal_mask@PAGE
	add x4, x4, signal_mask@PAGEOFF
	mov x5, #4               // invalid kernel sigset size
	mov x8, #22              // epoll_pwait
	svc #0
	cmn x0, #22
	b.ne fail

	mov x0, x19
	mov x1, #1
	mov x2, x20
	adrp x3, first_event@PAGE
	add x3, x3, first_event@PAGEOFF
	mov x8, #21
	svc #0
	cbnz x0, fail

	mov x0, #1
	mov x1, #0
	mov x8, #19
	svc #0
	tbnz x0, #63, fail
	mov x21, x0
	mov x0, x19
	mov x1, #1
	mov x2, x21
	adrp x3, second_event@PAGE
	add x3, x3, second_event@PAGEOFF
	mov x8, #21
	svc #0
	cbnz x0, fail

	mov x0, x19
	adrp x1, ready@PAGE
	add x1, x1, ready@PAGEOFF
	mov x2, #2
	mov x3, #0
	adrp x4, signal_mask@PAGE
	add x4, x4, signal_mask@PAGEOFF
	mov x5, #8
	mov x8, #22
	svc #0
	cmp x0, #2
	b.ne fail
	adrp x3, ready@PAGE
	add x3, x3, ready@PAGEOFF
	ldr w0, [x3]
	ldr w1, [x3, #16]
	and w0, w0, w1
	tbz w0, #0, fail          // EPOLLIN in both guest records
	ldr x0, [x3, #8]
	ldr x1, [x3, #24]
	eor x0, x0, x1
	adrp x2, first_event@PAGE
	add x2, x2, first_event@PAGEOFF
	adrp x3, second_event@PAGE
	add x3, x3, second_event@PAGEOFF
	ldr x2, [x2, #8]
	ldr x3, [x3, #8]
	eor x2, x2, x3
	cmp x0, x2
	b.ne fail

	mov x0, x19
	mov x1, #2               // EPOLL_CTL_DEL ignores its event pointer
	mov x2, x20
	mov x3, #1
	mov x8, #21
	svc #0
	cbnz x0, fail

	mov x0, x19
	mov x1, #1               // unmapped result
	mov x2, #1
	mov x3, #0
	mov x4, #0
	mov x8, #22
	svc #0
	cmn x0, #14
	b.ne fail

	mov x0, #60
	b done
fail:
	mov x0, #97
done:
	mov x8, #93
	svc #0
	brk #0

.data
.p2align 3
first_event:
	.long 1, 0
	.quad 0x12ab34cd56ef7810
second_event:
	.long 1, 0
	.quad 0x89fe67dc45ab2301
signal_mask:
	.quad 0
ready:
	.space 32
