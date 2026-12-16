/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

.text
.globl _main
.p2align 2
_main:
	sub sp, sp, #32
	bl _pthread_self
	str x0, [sp, #16]
	mov x0, sp
	mov x1, #0
	adr x2, worker
	add x3, sp, #16
	bl _pthread_create
	cbnz w0, create_failed
	ldr x0, [sp]
	add x1, sp, #8
	bl _pthread_join
	cbnz w0, join_failed
	ldr x0, [sp, #8]
	cmp x0, #0x52
	b.ne corrupt_result
	mov x0, #46
	b finish
create_failed:
	mov x0, #91
	b finish
join_failed:
	mov x0, #92
	b finish
corrupt_result:
	mov x0, #93
finish:
	mov x16, #1
	svc #0x80

worker:
	stp x19, x30, [sp, #-16]!
	ldr x19, [x0]
	bl _pthread_self
	cbz x0, worker_failed
	cmp x0, x19
	b.eq worker_failed
	mrs x9, tpidrro_el0
	and x9, x9, #~7
	cbz x9, worker_failed
	ldr x10, [x9]
	cmp x0, x10
	b.ne worker_failed
	mov x0, #0x52
	b worker_return
worker_failed:
	mov x0, #0
worker_return:
	ldp x19, x30, [sp], #16
	ret
