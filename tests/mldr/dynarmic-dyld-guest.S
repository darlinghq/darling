/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

.text
.globl _main
.p2align 2
_main:
	bl _getpid
	cmp w0, #0
	b.le fail
	mov x0, #44
	b finish
fail:
	mov x0, #97
finish:
	mov x16, #1
	svc #0x80     // Darwin exit
