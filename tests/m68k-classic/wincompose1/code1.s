| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the window composition fixture wincompose1: a 68k application that is aware of other programs, so its windows are windows of
| the window system. On a Mac what a window shows is in the screen's memory (Imaging With QuickDraw, "The GrafPort Record": a window's
| portBits is the screen's BitMap), so a program reads back through qd.screenBits what QuickDraw drew in its windows, and a value it writes
| there replaces the window's pixel even when the screen held that value before QuickDraw drew over it. The program paints and erases a
| window and reads the screen's memory after each, writes a black value where it erased and asks QuickDraw for the pixel, and reads the
| screen where a second window in front was painted, before and after that window goes away; the part of the first window that the
| second one uncovered gets an update event. What it finds goes to "WINCOMP1.result".
	.include "wincompose1.inc"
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
	move.w G_SB_ROWBYTES(a5),d0
	andi.w #0x3FFF,d0
	move.w d0,G_RECORD + R_ROWBYTES(a5)

	| the first window: content at 60, 40 to 160, 240 on the screen
	clr.l -(sp)
	clr.l -(sp)
	pea rect_first(pc)
	pea title(pc)
	move.w #0x0100,-(sp)		| visible
	move.w #2,-(sp)			| plainDBox
	move.l #-1,-(sp)		| in front
	clr.w -(sp)
	clr.l -(sp)
	.word _NewWindow
	move.l (sp)+,G_FIRST(a5)
	beq done
	move.w #1,G_RECORD + R_STAGE(a5)
	move.l G_FIRST(a5),-(sp)
	.word _SetPort

	| 1: painted black; the screen at 96, 80 (local 56, 20) shows it
	pea rect_local(pc)
	.word _PaintRect
	move.w #96,d0
	move.w #80,d1
	bsr screen_at
	move.l (a0),G_RECORD + R_PAINTED(a5)
	move.w #2,G_RECORD + R_STAGE(a5)

	| 2: erased; the screen there is white
	pea rect_local(pc)
	.word _EraseRect
	move.w #96,d0
	move.w #80,d1
	bsr screen_at
	move.l (a0),G_RECORD + R_ERASED(a5)
	move.w #3,G_RECORD + R_STAGE(a5)

	| 3: the black value written there, erased by QuickDraw, written again: the window's pixel is black
	move.w #96,d0
	move.w #80,d1
	bsr screen_at
	move.l G_RECORD + R_PAINTED(a5),(a0)
	pea rect_local(pc)
	.word _EraseRect
	move.w #96,d0
	move.w #80,d1
	bsr screen_at
	move.l G_RECORD + R_PAINTED(a5),(a0)
	clr.w -(sp)
	move.l #0x00140038,-(sp)	| v 20, h 56
	.word _GetPixel
	move.b (sp)+,d0
	andi.w #1,d0
	move.w d0,G_RECORD + R_REWRITE(a5)
	pea rect_local(pc)
	.word _EraseRect
	move.w #4,G_RECORD + R_STAGE(a5)

	| 4: a second window in front, content at 100, 128 to 140, 200, painted black
	clr.l -(sp)
	clr.l -(sp)
	pea rect_second(pc)
	pea title(pc)
	move.w #0x0100,-(sp)
	move.w #2,-(sp)
	move.l #-1,-(sp)
	clr.w -(sp)
	clr.l -(sp)
	.word _NewWindow
	move.l (sp)+,G_SECOND(a5)
	beq done
	move.l G_SECOND(a5),-(sp)
	.word _SetPort
	pea rect_local(pc)
	.word _PaintRect
	move.w #128,d0
	move.w #110,d1
	bsr screen_at
	move.l (a0),G_RECORD + R_FRONT(a5)
	move.w #5,G_RECORD + R_STAGE(a5)

	| the updates the two windows have from being shown are answered
	bsr answer_updates
	clr.w G_RECORD + R_UPDATE(a5)

	| 5: the second window goes away: the screen there shows the first window again
	move.l G_FIRST(a5),-(sp)
	.word _SetPort
	move.l G_SECOND(a5),-(sp)
	.word _DisposeWindow
	move.w #128,d0
	move.w #110,d1
	bsr screen_at
	move.l (a0),G_RECORD + R_UNCOVERED(a5)
	move.w #6,G_RECORD + R_STAGE(a5)

	| 6: what the second window covered of the first is drawn again: an update event for the first window (Inside Macintosh volume I,
	| Window Manager, "How a Window Is Drawn")
	bsr answer_updates
	move.w #7,G_RECORD + R_STAGE(a5)
done:
	bsr write_result
	.word _ExitToShell

| answers the update events there are (BeginUpdate, EndUpdate); R_UPDATE is set when one is for the first window
answer_updates:
	moveq #50,d3
1:	clr.w -(sp)
	move.w #0x0040,-(sp)		| updateMask
	pea G_EVENT(a5)
	.word _GetNextEvent
	move.w (sp)+,d0			| the Boolean is the high byte
	tst.w d0
	beq.s 2f
	move.l G_EVENT + 2(a5),d0	| message: the window
	cmp.l G_FIRST(a5),d0
	bne.s 3f
	move.w #1,G_RECORD + R_UPDATE(a5)
3:	move.l d0,-(sp)
	.word _BeginUpdate
	move.l G_EVENT + 2(a5),-(sp)
	.word _EndUpdate
2:	dbra d3,1b
	rts

| the address of the screen's memory at global h = d0, v = d1 (the depth is rowBytes * 8 / 640: the screen is 640 pixels wide), in a0
screen_at:
	movea.l G_SB_BASE(a5),a0
	move.w G_SB_ROWBYTES(a5),d2
	andi.l #0x3FFF,d2
	mulu.w d2,d1
	adda.l d1,a0
	mulu.w d2,d0			| h * rowBytes / 640 = h * depth / 8
	divu.w #640,d0
	andi.l #0xFFFF,d0
	adda.l d0,a0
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
rect_first:	.word 60, 40, 160, 240		| top, left, bottom, right
rect_second:	.word 100, 128, 140, 200
rect_local:	.word 0, 0, 100, 200		| the whole content (larger than the second window's, clipped)
title:		.byte 0, 0
result_name:	.byte 15
	.ascii "WINCOMP1.result"
