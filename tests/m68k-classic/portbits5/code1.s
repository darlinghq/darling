| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the window storage fixture portbits5, an application of Mac OS before Color QuickDraw. It makes a window in storage of its own (the wStorage of
| NewWindow), keeps a copy of the portBits in that record, stores a BitMap of its own into it in pieces (its base address and row size by stores, its bounds by SetRect on the record; a program that draws a glyph or a shape off screen does
| that) and paints a rectangle, which has to be in that BitMap and not in the window (Inside Macintosh: Imaging With QuickDraw, "GrafPort": the
| drawing goes where portBits says). It then stores the window's saved portBits back and paints another rectangle, which has to be in the window.
| The results go to the file "PORTBITS5.result".
	.include "portbits5.inc"
	.text
seg1_start:
	.word 0, 1

	.macro PIXEL h, v, field
	clr.w -(sp)
	move.w #\h,-(sp)
	move.w #\v,-(sp)
	.word _GetPixel
	move.w (sp)+,G_RECORD + \field(a5)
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
	pea G_WS(a5)			| the storage of the window is the program's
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

	| a copy of the window's portBits, as a program keeps it to give the window its bits back later
	move.w #2,G_RECORD + R_STAGE(a5)
	lea G_WS(a5),a0
	lea G_SAVED(a5),a1
	moveq #13,d0
1:	move.b 2(a0,d0.w),(a1,d0.w)
	dbra d0,1b
	move.l G_SAVED(a5),G_RECORD + R_BASE(a5)

	| a 32 by 32 BitMap of the program, cleared; the port draws into it
	move.w #3,G_RECORD + R_STAGE(a5)
	lea G_BUF(a5),a0
	moveq #31,d0
1:	clr.l (a0)+
	dbra d0,1b
	lea G_BUF(a5),a0
	move.l a0,G_BM(a5)
	move.w #4,G_BM + 4(a5)
	clr.l G_BM + 6(a5)		| top 0, left 0
	move.l #0x00200020,G_BM + 10(a5) | bottom 32, right 32
	lea G_WS + 2(a5),a1
	lea G_BM(a5),a2
	moveq #2,d0
1:	move.w (a2)+,(a1)+		| baseAddr and rowBytes into portBits of the storage of the window
	dbra d0,1b
	pea G_WS + 8(a5)		| the bounds of the BitMap are stored by a call, as a program that builds a rectangle in place does
	move.w #0,-(sp)
	move.w #0,-(sp)
	move.w #32,-(sp)
	move.w #32,-(sp)
	.word _SetRect
	pea G_WS(a5)
	.word _SetPort			| (the window is its own storage)
	move.l G_QD_THEPORT(a5),a0
	move.l 2(a0),G_RECORD + R_OFF_BASE(a5)
	pea rect_off(pc)
	.word _PaintRect

	move.w #4,G_RECORD + R_STAGE(a5)
	| the bit at (h 12, v 15): byte 15 * 4 + 1, bit 7 - 12 % 8 = 3; (25, 25): byte 25 * 4 + 3, bit 7 - 1 = 6
	moveq #0,d0
	btst #3,G_BUF + 61(a5)
	beq.s 2f
	move.w #0x0100,d0
2:	move.w d0,G_RECORD + R_OFF_PAINTED(a5)
	moveq #0,d0
	btst #6,G_BUF + 103(a5)
	beq.s 3f
	move.w #0x0100,d0
3:	move.w d0,G_RECORD + R_OFF_OUT(a5)

	move.w #5,G_RECORD + R_STAGE(a5)
	lea G_WS + 2(a5),a1
	lea G_SAVED(a5),a2
	moveq #6,d0
1:	move.w (a2)+,(a1)+		| the window's own BitMap back into portBits of the storage
	dbra d0,1b
	pea G_WS(a5)
	.word _SetPort
	move.l G_QD_THEPORT(a5),a0
	move.l 2(a0),G_RECORD + R_BACK_BASE(a5)
	PIXEL 12, 15, R_WIN_UNTOUCHED
	pea rect_win(pc)
	.word _PaintRect
	PIXEL 65, 65, R_WIN_PAINTED

	move.w #6,G_RECORD + R_STAGE(a5)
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
rect_w:		.word 60, 40, 200, 240		| top, left, bottom, right (global)
rect_all:	.word 0, 0, 140, 200		| the port, local
rect_off:	.word 10, 10, 20, 20		| top, left, bottom, right in the coordinates of the BitMap of the program (and of the window)
rect_win:	.word 60, 60, 70, 70		| local
title_w:	.byte 4
	.ascii "bits"
	.even
result_name:	.byte 16
	.ascii "PORTBITS5.result"
