/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

.text
.globl _start
.p2align 2
_start:
	sub sp, sp, #48
	adrp x19, delivered@PAGE
	add x19, x19, delivered@PAGEOFF
	mov x22, #0x800                // SIGUSR2, the temporary mask
	mov x23, #0x200                // SIGUSR1, the initial mask
	str x22, [sp, #32]

	adr x1, receive
	mov x2, #4                     // SA_SIGINFO
	stp x1, x2, [sp]
	stp xzr, xzr, [sp, #16]
	mov x0, #10                    // Linux SIGUSR1
	bl install
	mov x0, #14                    // Linux SIGALRM
	bl install
	bl install_mask

	add x0, sp, #32
	mov x1, #4                     // Invalid signal-mask size
	mov x8, #133                   // Linux rt_sigsuspend
	svc #0
	cmn x0, #38
	b.eq unsupported
	cmn x0, #22
	b.ne fail
	mov x0, #1                     // Invalid guest pointer
	mov x1, #8
	mov x8, #133
	svc #0
	cmn x0, #14
	b.ne fail

	mov x24, #10                   // A signal already pending when we suspend
	mov x8, #172                   // Linux getpid
	svc #0
	mov x1, x24
	mov x8, #129                   // Linux kill
	svc #0
	cbnz x0, fail
	bl check_suspend

	mov x24, #14
	orr x23, x23, #0x2000          // Also hold SIGALRM until sigsuspend
	bl install_mask
	stp xzr, xzr, [sp]
	mov x9, #50000
	stp xzr, x9, [sp, #16]
	mov x0, #0                     // ITIMER_REAL
	mov x1, sp
	mov x2, #0
	mov x8, #103                   // Linux setitimer
	svc #0
	cbnz x0, fail
	bl check_suspend
	mov x0, #57
	b done

install:
	mov x1, sp
	mov x2, #0
	mov x3, #8
	mov x8, #134                   // Linux rt_sigaction
	svc #0
	cbnz x0, fail
	ret

install_mask:
	str x23, [sp, #40]
	mov x0, #2                     // SIG_SETMASK
	add x1, sp, #40
	mov x2, #0
	mov x3, #8
	mov x8, #135                   // Linux rt_sigprocmask
	svc #0
	cbnz x0, fail
	ret

check_suspend:
	add x0, sp, #32
	mov x1, #8
	mov x8, #133
	svc #0
	cmn x0, #4                     // EINTR
	b.ne fail
	ldr w9, [x19]
	cmp w9, w24
	b.ne fail
	mov x0, #2
	mov x1, #0
	add x2, sp, #40
	mov x3, #8
	mov x8, #135
	svc #0
	cbnz x0, fail
	ldr x9, [sp, #40]
	cmp x9, x23
	b.ne fail
	ret

receive:
	cmp x0, x24
	b.ne fail
	ldr x9, [x2, #40]              // Linux AArch64 ucontext.uc_sigmask
	cmp x9, x23
	b.ne fail
	mov x9, #1
	sub x10, x0, #1
	lsl x9, x9, x10
	orr x10, x9, x22               // Temporary mask plus the delivered signal
	sub sp, sp, #16
	mov x0, #2
	mov x1, #0
	mov x2, sp
	mov x3, #8
	mov x8, #135
	svc #0
	cbnz x0, fail
	ldr x9, [sp]
	cmp x9, x10
	b.ne fail
	add sp, sp, #16
	str w24, [x19]
	ret

unsupported:
	mov x0, #97
	b done
fail:
	mov x0, #96
done:
	mov x8, #94                    // Linux exit_group
	svc #0
	brk #0

.data
.p2align 2
delivered:
	.long 0
