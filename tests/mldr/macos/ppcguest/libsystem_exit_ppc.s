; SPDX-License-Identifier: GPL-3.0-only
; Raw exit(2) stub for standalone ppc guests that link without glue.c's libc exit().
	.text
	.globl _exit
	.align 2
_exit:
	li r0, 1
	sc
	trap
