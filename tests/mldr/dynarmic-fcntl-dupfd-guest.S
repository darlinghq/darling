/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

.set LINUX_CLOSE, 57
.set LINUX_FCNTL, 25
.set F_DUPFD, 0
.set F_GETFD, 1
.set F_DUPFD_CLOEXEC, 1030
.set MIN_FD, 128

.text
.globl _start
.p2align 2
_start:
    mov x0, #1                  // Standard output remains open throughout.
    mov x1, #F_GETFD
    mov x8, #LINUX_FCNTL
    svc #0
    tbnz x0, #63, fail
    mov x20, x0

    mov x0, #1
    mov x1, #F_DUPFD_CLOEXEC
    mov x2, #MIN_FD
    mov x8, #LINUX_FCNTL
    svc #0
    cmn x0, #38                 // ENOSYS
    b.eq unsupported
    cmp x0, #MIN_FD
    b.lt fail
    mov x19, x0
    mov x1, #F_GETFD
    mov x8, #LINUX_FCNTL
    svc #0
    cmp x0, #1                  // FD_CLOEXEC
    b.ne fail

    mov x0, #1
    mov x1, #F_DUPFD
    add x2, x19, #1
    mov x8, #LINUX_FCNTL
    svc #0
    cmp x0, x19
    b.le fail
    mov x21, x0
    mov x1, #F_GETFD
    mov x8, #LINUX_FCNTL
    svc #0
    cbnz x0, fail

    mov x0, x21
    mov x8, #LINUX_CLOSE
    svc #0
    cbnz x0, fail
    mov x0, x19
    mov x8, #LINUX_CLOSE
    svc #0
    cbnz x0, fail

    mov x0, #1
    mov x1, #F_GETFD
    mov x8, #LINUX_FCNTL
    svc #0
    cmp x0, x20
    b.ne fail

    mov x0, #-1
    mov x1, #F_DUPFD_CLOEXEC
    mov x2, #MIN_FD
    mov x8, #LINUX_FCNTL
    svc #0
    cmn x0, #9                  // EBADF
    b.ne fail

    mov x0, #1
    mov x1, #F_DUPFD
    mov x2, #-1
    mov x8, #LINUX_FCNTL
    svc #0
    cmn x0, #22                 // EINVAL
    b.ne fail

    mov x0, #0
    b exit
unsupported:
    mov x0, #97
    b exit
fail:
    mov x0, #98
exit:
    mov x16, #1                 // Darwin exit
    svc #0x80
