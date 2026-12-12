/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

.text
.globl _start
.p2align 2
_start:
	mov x0, #0
	mov x1, #0x4000
	mov x2, #3              // PROT_READ | PROT_WRITE
	mov x3, #0x22           // MAP_PRIVATE | MAP_ANONYMOUS
	mov x4, #-1
	mov x5, #0
	mov x8, #222            // Linux AArch64 mmap
	svc #0
	tbnz x0, #63, fail
	tst x0, #0x3fff
	b.ne fail
	mov x19, x0
	movz w21, #0x03c0
	movk w21, #0xd65f, lsl #16   // ret
	movz w20, #0x0060
	movk w20, #0x5280, lsl #16   // mov w0, #3
	stp w20, w21, [x19]

	mov x2, #5
	bl protect
	blr x19
	cmp w0, #3
	b.ne fail

	mov x2, #3
	bl protect
	add w20, w20, #0x20        // mov w0, #4
	str w20, [x19]
	mov x2, #5
	bl protect
	blr x19
	cmp w0, #4
	b.ne fail

	mov x0, x19
	mov x1, #0x4000
	mov x8, #215              // munmap
	svc #0
	cbnz x0, fail

	mov x0, #43
	b finish
protect:
	mov x0, x19
	mov x1, #0x4000
	mov x8, #226              // mprotect
	svc #0
	cbnz x0, fail
	ret
fail:
	mov x0, #97
finish:
	mov x16, #1
	svc #0x80               // Darwin exit
