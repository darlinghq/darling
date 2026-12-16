/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

.text
.globl _main
.p2align 2
_main:
	stp x29, x30, [sp, #-32]!
	mov x29, sp
	stp x19, x20, [sp, #16]
	mov x0, #0
	bl _dispatch_semaphore_create
	cbz x0, fail
	mov x19, x0
	mov x0, #0
	mov x1, #0
	bl _dispatch_get_global_queue
	cbz x0, fail
	mov x1, x19
	adr x2, worker
	bl _dispatch_async_f
	mov x0, #0
	movz x1, #0xf200
	movk x1, #0x2a05, lsl #16     // five seconds in nanoseconds
	movk x1, #1, lsl #32
	bl _dispatch_time
	mov x1, x0
	mov x0, x19
	bl _dispatch_semaphore_wait
	cbnz x0, fail
	adrp x9, worker_is_main@PAGE
	ldr w10, [x9, worker_is_main@PAGEOFF]
	cbnz w10, fail
	mov x0, #50
	b finish
fail:
	mov x0, #96
finish:
	mov x16, #1
	svc #0x80                     // Darwin exit

worker:
	stp x29, x30, [sp, #-32]!
	mov x29, sp
	str x19, [sp, #16]
	mov x19, x0
	bl _pthread_main_np
	adrp x9, worker_is_main@PAGE
	str w0, [x9, worker_is_main@PAGEOFF]
	mov x0, x19
	bl _dispatch_semaphore_signal
	ldr x19, [sp, #16]
	ldp x29, x30, [sp], #32
	ret

.data
.p2align 2
worker_is_main:
	.long -1
