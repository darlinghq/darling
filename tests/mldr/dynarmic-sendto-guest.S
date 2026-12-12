/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Write a datagram through a connected AF_UNIX socket on standard output.
 */

.set PAYLOAD_SIZE, 12

.text
.globl _start
.p2align 2
_start:
    mov x0, #1
    adr x1, payload
    mov x2, #PAYLOAD_SIZE
    mov x3, #0
    mov x4, #0
    mov x5, #0
    mov x8, #206                // AArch64 Linux sendto
    svc #0
    cmn x0, #38                 // ENOSYS
    b.eq unsupported
    cmp x0, #PAYLOAD_SIZE
    b.ne failure

    mov x0, #1
    mov x1, #0                  // Unmapped payload
    mov x2, #1
    mov x3, #0
    mov x4, #0
    mov x5, #0
    mov x8, #206
    svc #0
    cmn x0, #14                 // EFAULT
    b.ne failure

    mov x0, #1
    adr x1, payload
    mov x2, #PAYLOAD_SIZE
    mov x3, #0
    adr x4, payload             // The invalid length must be rejected before copying.
    mov x5, #129
    mov x8, #206
    svc #0
    cmn x0, #22                 // EINVAL
    b.ne failure

    mov x0, #58
    b exit
unsupported:
    mov x0, #97
    b exit
failure:
    mov x0, #98
exit:
    mov x16, #1                 // Darwin exit
    svc #0x80
payload:
    .ascii "ARM64 sendto"
