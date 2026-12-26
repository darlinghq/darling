| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the fixture coverbits1, an application of Mac OS before Color QuickDraw that draws the way games of the time did: it has two BitMaps of its own, a
| GrafPort of its own that draws into them, and shows a BitMap by copying it into the portBits of its window while its own port is the current one
| (Inside Macintosh: Imaging With QuickDraw, "CopyBits": the destination is any BitMap; the clip of the current port applies when it is that port's).
| After each copy it reads the pixels from the screen's memory. The results go to the file "COVERBIT.result".
	.include "coverbits1.inc"
	.text
seg1_start:
	.word 0, 1

	| CopyBits(@src, @window->portBits, &rect, &rect, srcCopy, NIL), then the first word of the window in the screen's memory
	.set WIN_TOP, 100
	.set WIN_LEFT, 96

	.macro COPY src, field, rect=rect_bm
	pea \src(a5)
	move.l G_WIN(a5),a0
	pea 2(a0)
	pea rect_bm(pc)
	pea \rect(pc)
	clr.w -(sp)
	clr.l -(sp)
	.word _CopyBits
	move.l G_QD_SCREENBITS(a5),a0
	move.w G_QD_SCREENBITS + 4(a5),d0
	mulu #WIN_TOP,d0
	add.l d0,a0
	move.w WIN_LEFT / 8(a0),G_RECORD + \field(a5)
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
	clr.l -(sp)
	pea rect_w(pc)
	pea title_w(pc)
	move.w #0x0100,-(sp)		| visible
	move.w #2,-(sp)			| plainDBox
	move.l #-1,-(sp)		| in front
	clr.w -(sp)
	clr.l -(sp)
	.word _NewWindow
	move.l (sp)+,G_WIN(a5)

	| the pixels of A are 0xAAAA, those of B 0x5555
	lea G_A(a5),a0
	lea G_B(a5),a1
	move.w #127,d0
1:	move.l #0xAAAAAAAA,(a0)+
	move.l #0x55555555,(a1)+
	dbra d0,1b
	lea G_A(a5),a0
	lea G_BMA(a5),a1
	bsr make_map
	lea G_B(a5),a0
	lea G_BMB(a5),a1
	bsr make_map

	move.w #2,G_RECORD + R_STAGE(a5)
	move.l G_WIN(a5),-(sp)
	.word _SetPort
	COPY G_BMA, R_OWN

	move.w #3,G_RECORD + R_STAGE(a5)
	pea G_PORT(a5)
	.word _OpenPort
	pea G_BMA(a5)
	.word _SetPortBits
	COPY G_BMB, R_A
	COPY G_BMA, R_B

	move.w #4,G_RECORD + R_STAGE(a5)
	pea G_BMB(a5)
	.word _SetPortBits
	COPY G_BMB, R_AGAIN
	move.l G_WIN(a5),-(sp)
	.word _SetPort
	clr.w -(sp)
	move.w #1,-(sp)
	clr.w -(sp)
	.word _GetPixel
	move.w (sp)+,G_RECORD + R_WINPIX(a5)

	| the first window's portBits is the screen's bit map: with another port current a copy into it is not clipped to what is visible of the window
	move.w #5,G_RECORD + R_STAGE(a5)
	clr.l -(sp)
	clr.l -(sp)
	pea rect_w(pc)
	pea title_w(pc)
	move.w #0x0100,-(sp)
	move.w #2,-(sp)
	move.l #-1,-(sp)
	clr.w -(sp)
	clr.l -(sp)
	.word _NewWindow
	move.l (sp)+,G_WIN2(a5)
	pea G_PORT(a5)
	.word _SetPort
	COPY G_BMA, R_OVER
	move.l G_WIN2(a5),-(sp)
	.word _SetPort
	clr.w -(sp)
	move.w #1,-(sp)
	clr.w -(sp)
	.word _GetPixel
	move.w (sp)+,G_RECORD + R_OVERPIX(a5)

	pea G_PORT(a5)
	.word _SetPort
	COPY G_BMB, R_BAR, rect_bar
	move.l G_QD_SCREENBITS(a5),a0
	move.w G_QD_SCREENBITS + 4(a5),d0
	mulu #8,d0
	add.l d0,a0
	move.w WIN_LEFT / 8(a0),G_RECORD + R_BAR(a5)

	move.w #6,G_RECORD + R_STAGE(a5)
	bsr write_result
	.word _ExitToShell

| a BitMap of 64 by 64 pixels at a0, its record at a1
make_map:
	move.l a0,(a1)+
	move.w #8,(a1)+
	clr.l (a1)+
	move.l #0x00400040,(a1)
	rts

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
rect_w:		.word WIN_TOP, WIN_LEFT, WIN_TOP + 64, WIN_LEFT + 64	| top, left, bottom, right (global)
rect_bm:	.word 0, 0, 64, 64
rect_bar:	.word -WIN_TOP, 0, 64 - WIN_TOP, 64	| the top of the screen, in the window's coordinates
title_w:	.byte 4
	.ascii "bits"
	.even
result_name:	.byte 15
	.ascii "COVERBIT.result"
