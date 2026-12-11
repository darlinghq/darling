; SPDX-License-Identifier: GPL-3.0-only
; Raw-syscall entry stub for a static ppc Mach-O: write(1, msg, 8); exit(main()). Darwin PPC: number in r0, sc.
	.text
	.globl	start
start:
	bl	_main
	mr	r30, r3
	li	r3, 1
	lis	r4, ha16(msg)
	addi	r4, r4, lo16(msg)
	li	r5, 8
	li	r0, 4
	sc
	nop
	mr	r3, r30
	li	r0, 1
	sc
	nop
	.cstring
msg:	.ascii	"hi ppc!\n"
