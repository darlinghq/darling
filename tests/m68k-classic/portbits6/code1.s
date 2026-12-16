| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the window port fixture portbits6 (portbits1 with the screen's memory: qd.screenBits), an application of Mac OS before Color QuickDraw. It makes a window with NewWindow, which has a
| GrafPort (Inside Macintosh volume I, QuickDraw: "GrafPort"; Toolbox Essentials: NewWindow), and reads the port's portBits as a BitMap: baseAddr
| at offset 2, rowBytes at 6, bounds at 8. It sets one pixel of the window directly in the memory baseAddr gives, the way programs of the time
| did, and asks QuickDraw (GetPixel) for it; it paints a rectangle with QuickDraw and reads a pixel of it directly. The results go to the file
| "PORTBITS6.result".
	.include "portbits6.inc"
	.text
seg1_start:
	.word 0, 1

| PIXELADDR h, v: a1 = the byte of local pixel (h, v) in the memory of portBits (a0 = the port), d2 = the number of its bit (7 is the leftmost)
	.macro PIXELADDR h, v
	move.l 2(a0),a1			| baseAddr
	move.w #\v,d0
	sub.w 8(a0),d0			| v - bounds.top
	move.w 6(a0),d1			| rowBytes
	muls.w d1,d0
	adda.l d0,a1
	move.w #\h,d0
	sub.w 10(a0),d0			| h - bounds.left
	move.w d0,d2
	lsr.w #3,d0
	ext.l d0
	adda.l d0,a1
	not.w d2
	and.w #7,d2
	.endm

| GLOBALPT h, v: G_PT = the global position of local (h, v)
	.macro GLOBALPT h, v
	move.w #\v,G_PT(a5)
	move.w #\h,G_PT + 2(a5)
	pea G_PT(a5)
	.word _LocalToGlobal
	.endm

| SCREENADDR: a1 = the byte of the global point G_PT in the memory of qd.screenBits, d2 = the number of its bit
	.macro SCREENADDR
	move.l G_SCR(a5),a1
	move.w G_PT(a5),d0
	sub.w G_SCR + 6(a5),d0
	move.w G_SCR + 4(a5),d1
	muls.w d1,d0
	adda.l d0,a1
	move.w G_PT + 2(a5),d0
	sub.w G_SCR + 8(a5),d0
	move.w d0,d2
	lsr.w #3,d0
	ext.l d0
	adda.l d0,a1
	not.w d2
	and.w #7,d2
	.endm

	.macro PIXEL h, v, field
	clr.w -(sp)
	move.w #\h,-(sp)
	move.w #\v,-(sp)
	.word _GetPixel
	move.w (sp)+,G_RECORD + \field(a5)
	.endm

	.macro BITOF h, v, field
	move.l G_QD_THEPORT(a5),a0
	PIXELADDR \h, \v
	moveq #0,d0
	btst d2,(a1)
	beq.s 1f
	move.w #0x0100,d0
1:	move.w d0,G_RECORD + \field(a5)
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

	move.w #2,G_RECORD + R_STAGE(a5)
	move.l G_QD_THEPORT(a5),a0
	move.l 2(a0),G_RECORD + R_BASE(a5)
	move.w 6(a0),G_RECORD + R_ROWBYTES(a5)
	move.l 8(a0),G_RECORD + R_BOUNDS(a5)
	move.l 12(a0),G_RECORD + R_BOUNDS + 4(a5)
	PIXEL 20, 30, R_BEFORE

	move.w #3,G_RECORD + R_STAGE(a5)
	| set the pixel at local (20, 30) in the memory of portBits
	move.l G_QD_THEPORT(a5),a0
	PIXELADDR 20, 30
	bset d2,(a1)
	PIXEL 20, 30, R_WRITTEN

	| the pixel that was set through portBits, read through qd.screenBits at its global position
	move.l G_SCR(a5),G_RECORD + R_SCRBASE(a5)
	GLOBALPT 20, 30
	SCREENADDR
	moveq #0,d0
	btst d2,(a1)
	beq.s 1f
	move.w #0x0100,d0
1:	move.w d0,G_RECORD + R_VIA_PORT(a5)
	| a pixel set through qd.screenBits, asked of QuickDraw
	GLOBALPT 70, 30
	SCREENADDR
	bset d2,(a1)
	PIXEL 70, 30, R_VIA_SCR

	move.w #4,G_RECORD + R_STAGE(a5)
	pea rect_black(pc)
	.word _PaintRect
	BITOF 50, 40, R_PAINTED
	BITOF 60, 40, R_LAST
	GLOBALPT 50, 40
	SCREENADDR
	moveq #0,d0
	btst d2,(a1)
	beq.s 1f
	move.w #0x0100,d0
1:	move.w d0,G_RECORD + R_PAINT_SCR(a5)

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
rect_w:		.word 60, 40, 200, 240		| top, left, bottom, right (global)
rect_all:	.word 0, 0, 140, 200		| the port, local
rect_black:	.word 40, 50, 41, 58		| local: one row of 8 pixels, h 50 to 57
title_w:	.byte 4
	.ascii "bits"
	.even
result_name:	.byte 16
	.ascii "PORTBITS6.result"
