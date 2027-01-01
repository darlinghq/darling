| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the width1 fixture: main. Asks FMSwapFont for Geneva 9 and reads the global width table that the low-memory globals
| WidthPtr and WidthTabHandle point to, then measures the same characters with CharWidth, writes both to WIDTH1.result and ends.
	.include "width1.inc"
	.text
seg1_start:
	.word 0, 1
main:
	pea -4(a5)
	.word _InitGraf
	.word _InitFonts
	.word _InitWindows
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)
	| the request: Geneva (3), 9 points, plain, scale 1/1
	lea G_INREC(a5),a0
	move.w #3,(a0)+
	move.w #9,(a0)+
	clr.w (a0)+			| face 0 and needBits FALSE
	clr.w (a0)+			| device
	move.l #0x00010001,(a0)+	| numer (v, h)
	move.l #0x00010001,(a0)+	| denom
	clr.l -(sp)
	pea G_INREC(a5)
	.word _FMSwapFont
	addq.l #4,sp
	move.l WidthPtr,G_RECORD + R_PTR(a5)
	move.l WidthTabHandle,a0
	move.l (a0),a0
	move.l a0,G_RECORD + R_HANDLE(a5)
	move.l 4 * 0x31(a0),G_RECORD + R_TAB1(a5)
	move.l 4 * 0x57(a0),G_RECORD + R_TABW(a5)
	move.w TAB_FSIZE(a0),G_RECORD + R_FSIZE(a5)
	move.w TAB_TABSIZE(a0),G_RECORD + R_TABSIZE(a5)
	move.w #3,-(sp)
	.word _TextFont
	move.w #9,-(sp)
	.word _TextSize
	clr.w -(sp)
	move.w #0x31,-(sp)
	.word _CharWidth
	move.w (sp)+,G_RECORD + R_CW1(a5)
	clr.w -(sp)
	move.w #0x57,-(sp)
	.word _CharWidth
	move.w (sp)+,G_RECORD + R_CWW(a5)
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
	.ascii "WIDTH1.result"
