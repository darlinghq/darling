// SPDX-License-Identifier: GPL-3.0-only
// Test dylib: hand-written BSD syscall stubs plus a data pointer that needs a rebase.
.text
.globl _sys_write
.p2align 2
_sys_write:
	mov x16, #4
	svc #0x80
	ret
.globl _sys_exit
.p2align 2
_sys_exit:
	mov x16, #1
	svc #0x80
	brk #0
.data
.globl _sys_ptr
.p2align 3
_sys_ptr:
	.quad _sys_write
.globl _sys_tbl
.p2align 3
_sys_tbl:
	.rept 24
	.quad _sys_write
	.endr
