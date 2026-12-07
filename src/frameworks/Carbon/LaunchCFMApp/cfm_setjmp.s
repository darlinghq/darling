# SPDX-License-Identifier: GPL-3.0-only
# __setjmp and longjmp of the CFM StdCLib, for PEF fragments (see cfm_stdclib.h for the contract). Our own
# code, from the PowerPC register conventions of the Mac OS X ABI Function Call Guide (32-bit PowerPC) and
# Mac OS Runtime Architectures chapter 2 (the TOC pointer is saved at 20(SP) by the caller's glue).
# This file is not built: cfm_stdclib.c holds its words, and tests/ppc-cfm/check_stdclib_asm.sh assembles
# this text with llvm-mc and fails if they differ. The last word, cfm_table, is patched at run time with the
# address of the slot table.
#
# The jmp_buf of the caller holds one word, the address of a slot (SLOT bytes) in a table of SLOTS. A slot is:
#    0 key (the jmp_buf address; 0 is free)     4 r1      8 TOC (r2 of the caller)    12 LR     16 CR
#   20 r13 to r31 (19 words)                   96 f14 to f31 (18 doubles)
# r3 is the jmp_buf, r4 the value of longjmp. r0, r9, r11 and r12 are scratch.
	.set SLOTS, 64
	.set SLOT, 240
	.text
	.globl cfm_setjmp
cfm_setjmp:
	mflr 0                      # the return address
	bcl 20, 31, 1f
1:	mflr 11
	mtlr 0
	lwz 11, cfm_table-1b(11)    # r11: the table, by the pc-relative word at the end
	addi 9, 11, -SLOT
	li 12, SLOTS
	mtctr 12
2:	addi 9, 9, SLOT            # a slot that already has this jmp_buf as its key
	lwz 12, 0(9)
	cmpw 12, 3
	beq 5f
	bdnz 2b
	addi 9, 11, -SLOT
	li 12, SLOTS
	mtctr 12
3:	addi 9, 9, SLOT            # else the first free slot, claimed atomically
4:	lwarx 12, 0, 9
	cmpwi 12, 0
	bne 6f
	stwcx. 3, 0, 9
	bne- 4b
	b 5f
6:	bdnz 3b
	trap                        # table full
5:	lwz 12, 20(1)             # the caller's TOC, which its glue saved there
	stw 1, 4(9)
	stw 12, 8(9)
	stw 0, 12(9)
	mfcr 12
	stw 12, 16(9)
	stmw 13, 20(9)
	stfd 14, 96(9)
	stfd 15, 104(9)
	stfd 16, 112(9)
	stfd 17, 120(9)
	stfd 18, 128(9)
	stfd 19, 136(9)
	stfd 20, 144(9)
	stfd 21, 152(9)
	stfd 22, 160(9)
	stfd 23, 168(9)
	stfd 24, 176(9)
	stfd 25, 184(9)
	stfd 26, 192(9)
	stfd 27, 200(9)
	stfd 28, 208(9)
	stfd 29, 216(9)
	stfd 30, 224(9)
	stfd 31, 232(9)
	stw 9, 0(3)                 # the jmp_buf gets the slot's address and nothing else
	lwz 2, 8(9)                 # r2 is the caller's TOC on return
	li 3, 0
	blr
	.globl cfm_longjmp
cfm_longjmp:
	bcl 20, 31, 1f
1:	mflr 11
	lwz 11, cfm_table-1b(11)
	lwz 9, 0(3)                 # the slot, if setjmp ran on this jmp_buf
	subf 12, 11, 9
	cmplwi 12, SLOTS*SLOT
	bge 2f
	lwz 12, 0(9)
	cmpw 12, 3
	bne 2f
	lmw 13, 20(9)
	lfd 14, 96(9)
	lfd 15, 104(9)
	lfd 16, 112(9)
	lfd 17, 120(9)
	lfd 18, 128(9)
	lfd 19, 136(9)
	lfd 20, 144(9)
	lfd 21, 152(9)
	lfd 22, 160(9)
	lfd 23, 168(9)
	lfd 24, 176(9)
	lfd 25, 184(9)
	lfd 26, 192(9)
	lfd 27, 200(9)
	lfd 28, 208(9)
	lfd 29, 216(9)
	lfd 30, 224(9)
	lfd 31, 232(9)
	lwz 12, 16(9)
	mtcrf 255, 12
	lwz 0, 12(9)
	mtlr 0
	lwz 1, 4(9)
	lwz 2, 8(9)
	mr 3, 4                     # a value of 0 becomes 1
	cmpwi 3, 0
	bne 3f
	li 3, 1
3:	blr
2:	trap                        # not a jmp_buf of __setjmp
	.balign 4
	.globl cfm_table
cfm_table:
	.long 0
