/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

.text
.globl _start
.p2align 2
_start:
	sub sp, sp, #16
	mov x9, #-1
	str x9, [sp]
	mov x0, sp
	add x1, sp, #4
	mov x2, #0
	mov x8, #168                 // Linux getcpu
	svc #0
	cbnz x0, fail
	ldr x9, [sp]
	cbnz x9, fail
	mov x0, #51
	b finish
fail:
	mov x0, #95
finish:
	mov x16, #1
	svc #0x80                    // Darwin exit
