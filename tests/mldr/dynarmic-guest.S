/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

.text
.globl _start
.p2align 2
_start:
	// A static Darwin image starts with argc and argv, at a 16-byte aligned SP.
	mov x10, sp
	tst x10, #15
	b.ne fail
	ldr x10, [sp]
	cbz x10, fail
	ldr x10, [sp, #8]
	ldrb w9, [x10]
	cbz w9, fail

	// Userspace spin loops use these hints without installing signal handlers.
	yield
	sevl
	wfe

	sub sp, sp, #16
	mov x11, #40
	str x11, [sp]
	ldxr x0, [sp]
	add x0, x0, #2
	stxr w12, x0, [sp]
	cbnz w12, fail
	ldr x0, [sp]
	add sp, sp, #16
	mov x16, #1
	svc #0x80  // Darwin SYS_exit
fail:
	mov x0, #97
	mov x16, #1
	svc #0x80
