/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

.text
.globl _start
.p2align 2
_start:
    sub sp, sp, #32
    mov x0, sp
    add x1, sp, #16
    mov x8, #169               // AArch64 Linux gettimeofday
    svc #0
    cmn x0, #38                // ENOSYS
    b.eq unsupported
    cbnz x0, failure
    ldp x2, x3, [sp]
    cmp x2, #0
    b.le failure
    ldr w4, =1000000
    cmp x3, x4
    b.hs failure

    mov x0, sp
    mov x1, #1                 // Unmapped timezone result
    mov x8, #169
    svc #0
    cmn x0, #14                // EFAULT
    b.ne failure

    mov x0, #0
    mov x1, #0
    mov x8, #169
    svc #0
    cbnz x0, failure

    mov x0, #59
    b exit
unsupported:
    mov x0, #97
    b exit
failure:
    mov x0, #98
exit:
    mov x16, #1                // Darwin exit
    svc #0x80
