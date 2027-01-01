| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the widthcache1 fixture: main. Asks FMSwapFont for Geneva 9, Chicago 12 and Geneva 9 again (with needBits set) by turns, as a
| program that lays out text in two fonts does, and checks after every call that the global width table (WidthPtr) is of the size asked
| for; counts the ticks the calls take, then compares the table's widths of 'W' with CharWidth's, writes WIDTHCACHE1.result and ends.
	.include "widthcache1.inc"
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
	| once each first: the first use of a font loads what the system needs for it, which is not what is measured
	move.w #GENEVA,d0
	move.w #9,d1
	moveq #0,d2
	bsr swap_font
	move.w #CHICAGO,d0
	move.w #12,d1
	moveq #0,d2
	bsr swap_font
	move.l Ticks,d7
	move.w #ROUNDS - 1,d6
2:	move.w #GENEVA,d0
	move.w #9,d1
	moveq #0,d2
	bsr swap_font
	move.w #CHICAGO,d0
	move.w #12,d1
	moveq #0,d2
	bsr swap_font
	move.w #GENEVA,d0
	move.w #9,d1
	moveq #1,d2
	bsr swap_font
	dbra d6,2b
	move.l Ticks,d0
	sub.l d7,d0
	move.l d0,G_RECORD + R_TICKS(a5)
	| the widths of the last tables against CharWidth
	move.w #GENEVA,d0
	move.w #9,d1
	moveq #0,d2
	bsr swap_font
	move.l WidthPtr,a0
	move.l 4 * 0x57(a0),G_RECORD + R_TABG(a5)
	move.w #CHICAGO,d0
	move.w #12,d1
	moveq #0,d2
	bsr swap_font
	move.l WidthPtr,a0
	move.l 4 * 0x57(a0),G_RECORD + R_TABC(a5)
	move.w #GENEVA,-(sp)
	.word _TextFont
	move.w #9,-(sp)
	.word _TextSize
	clr.w -(sp)
	move.w #0x57,-(sp)
	.word _CharWidth
	move.w (sp)+,G_RECORD + R_CWG(a5)
	move.w #CHICAGO,-(sp)
	.word _TextFont
	move.w #12,-(sp)
	.word _TextSize
	clr.w -(sp)
	move.w #0x57,-(sp)
	.word _CharWidth
	move.w (sp)+,G_RECORD + R_CWC(a5)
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

| swap_font: FMSwapFont for family d0, size d1, plain, needBits d2, scale 1/1; counts the call, and a wrong call when the table that
| WidthPtr points to afterwards does not record the size d1. Keeps d6 and d7.
swap_font:
	lea G_INREC(a5),a0
	move.w d0,(a0)+
	move.w d1,(a0)+
	clr.b (a0)+			| face
	move.b d2,(a0)+			| needBits
	clr.w (a0)+			| device
	move.l #0x00010001,(a0)+	| numer (v, h)
	move.l #0x00010001,(a0)+	| denom
	move.w d1,-(sp)
	clr.l -(sp)
	pea G_INREC(a5)
	.word _FMSwapFont
	addq.l #4,sp
	move.w (sp)+,d1
	addq.l #1,G_RECORD + R_CALLS(a5)
	move.l WidthPtr,a0
	cmp.w TAB_FSIZE(a0),d1
	beq 1f
	addq.l #1,G_RECORD + R_WRONG(a5)
1:	rts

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

result_name:	.byte 18
	.ascii "WIDTHCACHE1.result"
