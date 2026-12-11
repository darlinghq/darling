/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

.text
.globl _start
.p2align 2
_start:
	sub sp, sp, #64
	mov x0, #0
	mov x1, #16384
	mov x2, #3
	mov x3, #0x22
	mov x4, #-1
	mov x5, #0
	mov x8, #222                  // Linux mmap
	svc #0
	tbnz x0, #63, fail
	mov x23, x0
	stp x0, xzr, [sp]
	str x1, [sp, #16]
	mov x0, sp
	mov x1, #0
	mov x8, #132                  // Linux sigaltstack
	svc #0
	cbnz x0, fail

	adr x1, guest_handler
	mov x2, #0x08000000           // SA_ONSTACK
	orr x2, x2, #4                // SA_SIGINFO
	stp x1, x2, [sp, #32]
	stp xzr, xzr, [sp, #48]
	mov x0, #10                   // Linux SIGUSR1
	add x1, sp, #32
	mov x2, #0
	mov x3, #8
	mov x8, #134                  // Linux rt_sigaction
	svc #0
	cbnz x0, fail
	mov x0, #5                    // Linux SIGTRAP
	add x1, sp, #32
	mov x2, #0
	mov x3, #8
	mov x8, #134
	svc #0
	cbnz x0, fail
	mov x0, #4                    // Linux SIGILL
	add x1, sp, #32
	mov x2, #0
	mov x3, #8
	mov x8, #134
	svc #0
	cbnz x0, fail
	mov x0, #11                   // Linux SIGSEGV
	add x1, sp, #32
	mov x2, #0
	mov x3, #8
	mov x8, #134
	svc #0
	cbnz x0, fail

	mov x25, #0
	mov x8, #172                  // Linux getpid
	svc #0
	mov x1, #10
	mov x8, #129                  // Linux kill
	svc #0
	cbnz x0, fail
	cmp x25, #0x52
	b.ne fail

trap_instruction:
	brk #0                        // synchronous guest SIGTRAP
	b fail
after_break:
	cmp x25, #0x53
	b.ne fail
illegal_instruction:
	.inst 0x2e004000              // reserved EXT V0.8B, V0.8B, V0.8B, #8
	b fail
after_illegal:
	br x23                        // address in the nonexecutable signal stack
after_fetch:

	mov x0, #36                   // realtime Linux signal
	add x1, sp, #32
	mov x2, #0
	mov x3, #8
	mov x8, #134
	svc #0
	cbnz x0, fail
	mov x4, #1
	lsl x4, x4, #35
	str x4, [sp]
	mov x0, #0                    // SIG_BLOCK
	mov x1, sp
	mov x2, #0
	mov x3, #8
	mov x8, #135                  // Linux rt_sigprocmask
	svc #0
	cbnz x0, fail
	mov x8, #172
	svc #0
	mov x21, x0
	mov x8, #178                  // Linux gettid
	svc #0
	mov x22, x0
	mov x24, #2
queue_realtime:
	mov x0, x21
	mov x1, x22
	mov x2, #36
	mov x8, #131                  // Linux tgkill
	svc #0
	cbnz x0, fail
	subs x24, x24, #1
	b.ne queue_realtime
	cmp x25, #0x53
	b.ne fail
	mov x0, #1                    // SIG_UNBLOCK
	mov x1, sp
	mov x2, #0
	mov x3, #8
	mov x8, #135
	svc #0
	cbnz x0, fail
	cmp x25, #0x55
	b.ne fail
	mov x0, #47
	b finish
fail:
	mov x0, #97
finish:
	mov x16, #1
	svc #0x80                     // Darwin exit

guest_handler:
	mov x9, sp
	cmp x9, x23
	b.ls fail
	add x10, x23, #4, lsl #12
	cmp x9, x10
	b.hs fail
	ldr w9, [x1]                  // siginfo.si_signo
	cmp w9, w0
	b.ne fail
	cmp w0, #36
	b.eq realtime
	cmp w0, #4
	b.eq illegal
	cmp w0, #11
	b.eq fetch
	cmp w0, #10
	b.ne breakpoint
	mov x9, #0x52
	str x9, [x2, #384]             // ucontext.mcontext.regs[25]
	ret
breakpoint:
	cmp w0, #5
	b.ne fail
	adr x9, trap_instruction
	adr x11, after_break
	mov x12, #0x53
	str x12, [x2, #384]
	b check_instruction_fault
illegal:
	adr x9, illegal_instruction
	adr x11, after_illegal
	b check_instruction_fault
fetch:
	mov x9, x23
	adr x11, after_fetch
check_instruction_fault:
	ldr x10, [x1, #16]            // siginfo.si_addr
	cmp x10, x9
	b.ne fail
	ldr x10, [x2, #440]           // ucontext.mcontext.pc
	cmp x10, x9
	b.ne fail
	str x11, [x2, #440]            // ucontext.mcontext.pc
	ret
realtime:
	ldr x9, [x2, #384]
	add x9, x9, #1
	str x9, [x2, #384]
	ret
