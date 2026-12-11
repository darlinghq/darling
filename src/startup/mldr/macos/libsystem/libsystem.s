// SPDX-License-Identifier: GPL-3.0-only
// Private libSystem.B.dylib step A: raw BSD syscall stubs, no dependencies. Syscall number in x16,
// `svc #0x80`; on failure the kernel sets the carry flag (b.cs) and returns errno in x0.
.text
.macro STUB name, num
.globl _\name
.p2align 2
_\name:
	mov x16, #\num
	svc #0x80
	b.cs Lseterr
	ret
.endm

STUB write, 4
STUB getpid, 20
STUB exit, 1     // no atexit handlers or stdio exist here, so exit and _exit are the same call
STUB _exit, 1

// select(0,0,0,0,&tv) as a sleep: usec = nsec / 1000, nsec >= 1e9 (unsigned) is EINVAL; `rem`
// is never written and a NULL `req` faults.
.globl _nanosleep
.p2align 2
_nanosleep:
	ldp x2, x3, [x0]
	mov x4, #0xca00
	movk x4, #0x3b9a, lsl #16
	cmp x3, x4
	b.hs Lnsec_bad
	sub sp, sp, #16
	mov x4, #1000
	udiv x3, x3, x4
	stp x2, x3, [sp]
	mov x4, sp
	mov x0, #0
	mov x1, #0
	mov x2, #0
	mov x3, #0
	mov x16, #93
	svc #0x80
	add sp, sp, #16  // does not touch the carry flag
	b.cs Lseterr
	mov x0, #0
	ret
Lnsec_bad:
	mov x0, #22
	b Lseterr

// ld64 wants dyld_stub_binder defined here; nothing calls it under -bind_at_load, so it traps.
.globl dyld_stub_binder
.p2align 2
dyld_stub_binder:
	brk #0

// Error tail: errno = x0, return -1.
.p2align 2
Lseterr:
	adrp x1, Lerrno@PAGE
	add x1, x1, Lerrno@PAGEOFF
	str w0, [x1]
	mov x0, #-1
	ret

// int *__error(void): the address of errno
.globl ___error
.p2align 2
___error:
	adrp x0, Lerrno@PAGE
	add x0, x0, Lerrno@PAGEOFF
	ret

.data
.p2align 2
Lerrno:
	.long 0
