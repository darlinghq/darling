| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the qderr1 fixture: main. Makes an 8-bit world current and reads QDError after two SetEntries calls. Writes the 32-byte result record to the file "QDERR1.result" in the default
| directory, then _ExitToShell.
	.include "qderr1.inc"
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
	.word _InitFonts
	.word _InitWindows
	.word _InitMenus
	.word _TEInit
	clr.l -(sp)
	.word _InitDialogs
	.word _InitCursor
	pea G_RECT(a5)
	clr.w -(sp)
	clr.w -(sp)
	move.w #16,-(sp)
	move.w #16,-(sp)
	.word _SetRect
	subq.l #2,sp
	pea G_GW(a5)
	move.w #8,-(sp)
	pea G_RECT(a5)
	clr.l -(sp)
	clr.l -(sp)
	clr.l -(sp)
	move.l #SEL_NEWGWORLD,d0
	.word _QDExtensions
	move.w (sp)+,G_RECORD + R_NEWGW(a5)
	bne 9f
	move.l G_GW(a5),-(sp)
	clr.l -(sp)
	move.l #SEL_SETGWORLD,d0
	.word _QDExtensions
	clr.l G_SPEC(a5)
	clr.l G_SPEC + 4(a5)
	move.w #250,-(sp)
	move.w #10,-(sp)
	pea G_SPEC(a5)
	.word _SetEntries
	clr.w -(sp)
	.word _QDError
	move.w (sp)+,G_RECORD + R_RANGE(a5)
	move.w #5,-(sp)
	clr.w -(sp)
	pea G_SPEC(a5)
	.word _SetEntries
	clr.w -(sp)
	.word _QDError
	move.w (sp)+,G_RECORD + R_OK(a5)
9:

	| the result file
	bsr clear_pb
	bsr set_name
	lea G_PB(a5),a0
	.word _HCreate
	tst.w d0
	beq 10f
	cmp.w #DUP_FN_ERR,d0
	bne finish
10:	bsr clear_pb
	bsr set_name
	move.b #FS_WR_PERM,G_PB + IO_PERMSSN(a5)
	lea G_PB(a5),a0
	.word _HOpen
	tst.w d0
	bne finish
	lea G_RECORD(a5),a0
	move.l a0,G_PB + IO_BUFFER(a5)
	move.l #RECORD_SIZE,G_PB + IO_REQCOUNT(a5)
	move.w #FS_FROM_START,G_PB + IO_POSMODE(a5)
	clr.l G_PB + IO_POSOFFSET(a5)
	lea G_PB(a5),a0
	.word _Write
	lea G_PB(a5),a0
	.word _Close
finish:
	.word _ExitToShell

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

result_name:	.byte 13
	.ascii "QDERR1.result"
