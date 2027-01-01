| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the screen memory fixture screenbits1, an application of Mac OS before Color QuickDraw that has the screen to itself (a SIZE resource without
| acceptSuspendResumeEvents). It makes a window, writes two pixels straight into the memory of the screen (qd.screenBits.baseAddr, as such programs do), one
| where the window shows its content and one on the desk, goes through the event loop, and then takes the window off the screen and shows it again, which
| the Window Manager paints from the window's port. The window must have taken the pixel it shows (GetPixel), and neither pixel may be lost. It then paints over the window through the Window Manager's port, whose bit image is the screen, and
| hides and shows the window again: what it painted stays.
| The results go to the file "SCREENBITS1.result".
	.include "screenbits1.inc"
	.text
seg1_start:
	.word 0, 1

| SCREENBIT h, v: a1 = the byte of the pixel at the global point (h, v) in the screen's memory (qd.screenBits), d2 = the number of its bit (7 is the leftmost)
	.macro SCREENBIT h, v
	move.l G_SB_BASE(a5),a1
	move.w #\v,d0
	sub.w G_SB_BOUNDS(a5),d0	| v - bounds.top
	move.w G_SB_ROWBYTES(a5),d1
	muls.w d1,d0
	adda.l d0,a1
	move.w #\h,d0
	sub.w G_SB_BOUNDS + 2(a5),d0	| h - bounds.left
	move.w d0,d2
	lsr.w #3,d0
	ext.l d0
	adda.l d0,a1
	not.w d2
	and.w #7,d2
	.endm

	.macro BITOF h, v, field
	SCREENBIT \h, \v
	moveq #0,d0
	btst d2,(a1)
	beq.s 1f
	move.w #0x0100,d0
1:	move.w d0,G_RECORD + \field(a5)
	.endm

	.macro PIXEL h, v, field
	clr.w -(sp)
	move.w #\h,-(sp)
	move.w #\v,-(sp)
	.word _GetPixel
	move.w (sp)+,G_RECORD + \field(a5)
	.endm

	.macro PASSES n
	moveq #\n - 1,d6
1:	clr.w -(sp)
	move.w #-1,-(sp)
	pea G_EVENT(a5)
	.word _GetNextEvent
	addq.l #2,sp
	dbra d6,1b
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
	move.l (sp)+,G_WIN(a5)
	move.l G_WIN(a5),-(sp)
	.word _SetPort
	pea rect_all(pc)
	.word _EraseRect
	PASSES 3

	move.w #2,G_RECORD + R_STAGE(a5)
	move.l G_SB_BASE(a5),G_RECORD + R_BASE(a5)
	move.w G_SB_ROWBYTES(a5),G_RECORD + R_ROWBYTES(a5)
	move.l G_SB_BOUNDS(a5),G_RECORD + R_BOUNDS(a5)
	move.l G_SB_BOUNDS + 4(a5),G_RECORD + R_BOUNDS + 4(a5)

	| the program writes two pixels into the screen's memory: one that the window shows, one on the desk, and goes through the event loop
	move.w #3,G_RECORD + R_STAGE(a5)
	SCREENBIT 100, 100
	bset d2,(a1)
	SCREENBIT 10, 300
	bset d2,(a1)
	PASSES 5
	PIXEL 60, 40, R_WIN_BEFORE

	| the window is taken off the screen and shown again: the Window Manager paints it, and the desk pixel is not in its way
	move.w #4,G_RECORD + R_STAGE(a5)
	move.l G_WIN(a5),-(sp)
	.word _HideWindow
	move.l G_WIN(a5),-(sp)
	.word _ShowWindow
	PASSES 5
	BITOF 100, 100, R_BLOCK_AFTER
	BITOF 10, 300, R_DESK_AFTER
	PIXEL 60, 40, R_WIN_AFTER

	| another pixel, once the screen has been looked at and painted: a later write is found like the first one
	SCREENBIT 110, 100
	bset d2,(a1)
	PASSES 5
	PIXEL 70, 40, R_WIN_AGAIN

	| the program draws with QuickDraw through a port whose bit image is the screen, the Window Manager's (Inside Macintosh volume I, Window
	| Manager: GetWMgrPort), over the window's content; that is in the screen's memory like a write, and the window keeps it when it is painted
	move.w #5,G_RECORD + R_STAGE(a5)
	pea G_WMGR(a5)
	.word _GetWMgrPort
	move.l G_WMGR(a5),-(sp)
	.word _SetPort
	pea rect_drawn(pc)
	.word _PaintRect
	move.l G_WIN(a5),-(sp)
	.word _SetPort
	PASSES 5
	PIXEL 85, 55, R_DRAWN_BEFORE
	move.l G_WIN(a5),-(sp)
	.word _HideWindow
	move.l G_WIN(a5),-(sp)
	.word _ShowWindow
	PASSES 5
	BITOF 125, 115, R_DRAWN_BLOCK
	PIXEL 85, 55, R_DRAWN_AFTER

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
rect_drawn:	.word 110, 120, 130, 140	| global, inside the window's content
title_w:	.byte 4
	.ascii "sbit"
	.even
result_name:	.byte 18
	.ascii "SCREENBITS1.result"
