/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

.text
.globl _start
.p2align 2
_start:
	mov x0, #0
	mov x1, #3                    // MFD_CLOEXEC | MFD_ALLOW_SEALING
	mov x8, #279                  // Linux memfd_create
	svc #0
	cmn x0, #14                   // EFAULT
	b.ne fail

	adr x0, name
	mov x1, #3
	mov x8, #279
	svc #0
	tbnz x0, #63, fail
	mov x19, x0
	mov x1, #1                    // F_GETFD
	mov x2, #0
	mov x8, #25                   // Linux fcntl
	svc #0
	cmp x0, #1                    // FD_CLOEXEC
	b.ne fail

	mov x0, x19
	adr x1, name
	mov x2, #1
	mov x8, #64                   // Linux write
	svc #0
	cmp x0, #1
	b.ne fail

	mov x0, x19
	mov x1, #1033                 // F_ADD_SEALS
	mov x2, #15                   // SEAL | SHRINK | GROW | WRITE
	mov x8, #25
	svc #0
	cbnz x0, fail
	mov x0, x19
	mov x1, #1034                 // F_GET_SEALS
	mov x2, #0
	mov x8, #25
	svc #0
	cmp x0, #15
	b.ne fail

	mov x0, x19
	adr x1, name
	mov x2, #1
	mov x8, #64
	svc #0
	cmn x0, #1                    // EPERM
	b.ne fail
	mov x0, x19
	mov x8, #57                   // Linux close
	svc #0
	cbnz x0, fail
	mov x0, #52
	b finish
fail:
	mov x0, #94
finish:
	mov x16, #1
	svc #0x80                     // Darwin exit

name:
	.asciz "arm64-snapshot"
