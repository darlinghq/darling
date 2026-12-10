| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the QuickDraw routines fixture qdmisc1, a 24-bit application. It paints a rectangle in a window and reads pixels with GetPixel, calls
| Pt2Rect and StuffHex, and writes the results to the file "QDMISC1.result".
	.include "qdmisc1.inc"
	.text
seg1_start:
	.word 0, 1

	.macro PIXEL h, v, field
	clr.w -(sp)
	move.w #\h,-(sp)
	move.w #\v,-(sp)
	.word _GetPixel
	move.w (sp)+,d0
	lsr.w #8,d0
	move.b d0,G_RECORD + \field(a5)
	.endm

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

	move.w #1,G_RECORD + R_STAGE(a5)
	clr.l -(sp)
	clr.l -(sp)			| in the application's heap
	pea rect_w(pc)
	pea title_w(pc)
	move.w #0x0100,-(sp)		| visible
	clr.w -(sp)			| documentProc
	move.l #-1,-(sp)		| in front
	clr.w -(sp)
	clr.l -(sp)
	.word _NewWindow
	move.l (sp)+,-(sp)
	.word _SetPort
	pea rect_all(pc)
	.word _EraseRect
	pea rect_black(pc)
	.word _PaintRect

	move.w #2,G_RECORD + R_STAGE(a5)
	PIXEL 15, 15, R_PIX
	PIXEL 30, 30, R_PIX + 1
	PIXEL 9, 15, R_PIX + 2
	PIXEL -5, -5, R_PIX + 3

	move.w #3,G_RECORD + R_STAGE(a5)
	| Pt2Rect(pt1, pt2, VAR rect): the points are passed by value (v in the high word)
	move.l #0x0028000A,-(sp)	| v 40, h 10
	move.l #0x0014001E,-(sp)	| v 20, h 30
	pea G_RECORD + R_RECT(a5)
	.word _Pt2Rect

	move.w #4,G_RECORD + R_STAGE(a5)
	pea G_RECORD + R_HEX(a5)
	pea hex_text(pc)
	.word _StuffHex

	move.w #5,G_RECORD + R_STAGE(a5)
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
rect_w:		.word 50, 50, 150, 250		| top, left, bottom, right (global)
rect_all:	.word 0, 0, 100, 200		| the port, local
rect_black:	.word 10, 10, 20, 20		| local: top, left, bottom, right
title_w:	.byte 4
	.ascii "pixl"
hex_text:	.byte 9
	.ascii "FF00 aa55"
	.even
result_name:	.byte 14
	.ascii "QDMISC1.result"
