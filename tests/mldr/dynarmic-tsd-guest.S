/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

.text
.globl _main
.p2align 2
_main:
	bl _pthread_self
	cbz x0, fail
	mrs x9, tpidrro_el0
	and x9, x9, #~7
	cbz x9, fail
	ldr x10, [x9]          // Darwin TSD slot 0 holds pthread_self().
	cmp x10, x0
	b.ne fail
	mov x0, #45
	b finish
fail:
	mov x0, #97
finish:
	mov x16, #1
	svc #0x80
