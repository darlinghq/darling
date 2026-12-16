/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

.text
.globl _start
.p2align 2
_start:
	sub sp, sp, #80
	adrp x19, delivered@PAGE
	add x19, x19, delivered@PAGEOFF

	adr x1, timer_handler
	mov x2, #4                    // SA_SIGINFO
	stp x1, x2, [sp]
	stp xzr, xzr, [sp, #16]
	mov x0, #14                   // Linux SIGALRM
	mov x1, sp
	mov x2, #0
	mov x3, #8
	mov x8, #134                  // Linux rt_sigaction
	svc #0
	cbnz x0, fail

	stp xzr, xzr, [sp]
	mov x10, #50000
	stp xzr, x10, [sp, #16]        // ITIMER_REAL, 50 ms one shot
	mov x0, #0
	mov x1, #1                    // Invalid input
	mov x2, #0
	mov x8, #103                  // Linux setitimer
	svc #0
	cmn x0, #38                    // Original backend returned ENOSYS
	b.eq unsupported
	cmn x0, #14
	b.ne fail

	mov x0, #0
	mov x1, sp
	mov x2, #1                    // Invalid old value destination
	mov x8, #103
	svc #0
	cmn x0, #14
	b.ne fail

	ldr w9, [x19]
	cbnz w9, fail
	mov x0, #1                    // CLOCK_MONOTONIC
	add x1, sp, #64
	mov x8, #113
	svc #0
	cbnz x0, fail
	ldr x20, [sp, #64]

	mov x0, #0
	mov x1, sp
	add x2, sp, #32
	mov x8, #103
	svc #0
	cbnz x0, fail
	ldp x9, x10, [sp, #48]
	orr x9, x9, x10
	cbnz x9, fail                  // Invalid output did not arm a timer

wait_signal:
	mov x12, #4096
wait_block:
	ldr w9, [x19]
	cmp w9, #14
	b.eq got_signal
	subs x12, x12, #1
	b.ne wait_block
	mov x0, #1
	add x1, sp, #64
	mov x8, #113
	svc #0
	cbnz x0, fail
	ldr x9, [sp, #64]
	sub x9, x9, x20
	cmp x9, #4
	b.lo wait_signal
	b fail

got_signal:
	mov x0, #0
	mov x1, #1
	mov x8, #102                  // Linux getitimer
	svc #0
	cmn x0, #14
	b.ne fail
	mov x0, #0
	add x1, sp, #32
	mov x8, #102
	svc #0
	cbnz x0, fail
	ldp x9, x10, [sp, #32]
	ldp x11, x12, [sp, #48]
	orr x9, x9, x10
	orr x11, x11, x12
	orr x9, x9, x11
	cbnz x9, fail
	mov x0, #56
	b done

unsupported:
	mov x0, #97
	b done
fail:
	mov x0, #96
done:
	mov x8, #94                   // Linux exit_group
	svc #0
	brk #0

timer_handler:
	str w0, [x19]
	ret

.data
.p2align 2
delivered:
	.long 0
