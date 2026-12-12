/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

.text
.globl _main
.p2align 2
_main:
	stp x29, x30, [sp, #-16]!
	mov x29, sp
	mov w0, #30                   // Darwin SIGUSR1
	adr x1, signal_handler
	bl _signal
	cmn x0, #1
	b.eq fail
	mov w0, #30
	bl _raise
	cbnz w0, fail
	adrp x9, observed@PAGE
	ldr w10, [x9, observed@PAGEOFF]
	cmp w10, #30
	b.ne fail
	mov x0, #48
	b finish
fail:
	mov x0, #98
finish:
	mov x16, #1
	svc #0x80                     // Darwin exit

signal_handler:
	adrp x9, observed@PAGE
	str w0, [x9, observed@PAGEOFF]
	ret

.data
.p2align 2
observed:
	.long 0
