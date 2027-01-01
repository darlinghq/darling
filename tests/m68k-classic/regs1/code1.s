| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the register fixture regs1: sets D1 and D2 to a long with a high half that is not zero, calls a Toolbox trap (SetRect) and writes D1 and D2
| as the trap leaves them to the file "RGS1.result". D0-D2 and A0-A1 are not preserved by a Toolbox routine (Inside Macintosh volume I, Using Assembly
| Language), and the glue that Apple's compilers put in programs indexes with the whole of a data register that was set from a word, so Darling leaves the
| high half of D1 clean; D2 keeps the value the program had, which a C runtime start-up relies on across _GetResource (GUESS.tsv C66).
	.include "regs1.inc"
	.text
seg1_start:
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)
	pea G_QD_THEPORT(a5)
	.word _InitGraf
	pea G_RECORD + R_RECT(a5)
	move.w #1,-(sp)
	move.w #2,-(sp)
	move.w #3,-(sp)
	move.w #4,-(sp)
	move.l #0x12345678,d1
	move.l #0x12345678,d2
	.word _SetRect
	move.l d1,G_RECORD + R_D1(a5)
	move.l d2,G_RECORD + R_D2(a5)
	bsr write_result
	.word _ExitToShell

write_result:
	bsr clear_pb
	bsr set_name
	lea G_PB(a5),a0
	.word _HCreate
	tst.w d0
	beq 10f
	cmp.w #DUP_FN_ERR,d0
	bne 20f
10:	bsr clear_pb
	bsr set_name
	move.b #FS_WR_PERM,G_PB + IO_PERMSSN(a5)
	lea G_PB(a5),a0
	.word _HOpen
	tst.w d0
	bne 20f
	lea G_RECORD(a5),a0
	move.l a0,G_PB + IO_BUFFER(a5)
	move.l #RECORD_SIZE,G_PB + IO_REQCOUNT(a5)
	move.w #FS_FROM_START,G_PB + IO_POSMODE(a5)
	clr.l G_PB + IO_POSOFFSET(a5)
	lea G_PB(a5),a0
	.word _Write
	lea G_PB(a5),a0
	.word _Close
20:	rts

clear_pb:
	lea G_PB(a5),a0
	moveq #PB_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	rts

set_name:
	lea result_name(pc),a0
	move.l a0,G_PB + IO_NAMEPTR(a5)
	rts

	.even
result_name:	.byte 11
	.ascii "RGS1.result"
