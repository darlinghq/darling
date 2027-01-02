| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the window picture fixture winpic1, a 24-bit application (Inside Macintosh: Toolbox Essentials, Window Manager, SetWindowPic and GetWindowPic). It makes
| an invisible window, records GetWindowPic of it, draws a picture (a black rectangle) with OpenPicture and ClosePicture, gives it to the window with SetWindowPic, shows
| the window and runs the event loop: the Window Manager draws the picture, so no update event may come and the rectangle's pixels are black in the window. Then
| SetWindowPic(window, NIL) and InvalRect must bring an update event. The record is written to "WINPIC1.result".
	.include "winpic1.inc"
	.text
seg1_start:
	.word 0, 1

	.macro PASSES count, field
	move.w #\count,d3
1:	clr.w -(sp)
	move.w #-1,-(sp)
	pea G_EVENT(a5)
	moveq #6,d0
	move.l d0,-(sp)
	clr.l -(sp)
	.word _WaitNextEvent
	move.w (sp)+,d0
	cmp.w #6,G_EVENT(a5)
	bne 2f
	addq.w #1,G_RECORD + \field(a5)
2:	subq.w #1,d3
	bne 1b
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
	clr.w -(sp)			| invisible
	clr.w -(sp)			| documentProc
	move.l #-1,-(sp)		| in front
	clr.w -(sp)
	clr.l -(sp)
	.word _NewWindow
	move.l (sp)+,G_WIN(a5)
	move.l G_WIN(a5),-(sp)
	.word _SetPort

	move.w #2,G_RECORD + R_STAGE(a5)
	clr.l -(sp)
	move.l G_WIN(a5),-(sp)
	.word _GetWindowPic
	move.l (sp)+,G_RECORD + R_GET0(a5)

	move.w #3,G_RECORD + R_STAGE(a5)
	clr.l -(sp)
	pea rect_pic(pc)
	.word _OpenPicture
	pea rect_ink(pc)
	.word _PaintRect
	.word _ClosePicture
	move.l (sp)+,G_RECORD + R_PIC(a5)

	move.w #4,G_RECORD + R_STAGE(a5)
	move.l G_WIN(a5),-(sp)
	move.l G_RECORD + R_PIC(a5),-(sp)
	.word _SetWindowPic
	clr.l -(sp)
	move.l G_WIN(a5),-(sp)
	.word _GetWindowPic
	move.l (sp)+,G_RECORD + R_GET1(a5)

	move.w #5,G_RECORD + R_STAGE(a5)
	move.l G_WIN(a5),-(sp)
	move.w #0x0100,-(sp)
	.word _ShowHide
	PASSES 30, R_UPD1

	move.w #6,G_RECORD + R_STAGE(a5)
	clr.w -(sp)
	move.w #20,-(sp)		| h
	move.w #20,-(sp)		| v
	.word _GetPixel
	move.w (sp)+,d0
	lsr.w #8,d0			| a Boolean result is the high byte of its word
	and.w #1,d0
	move.w d0,G_RECORD + R_PXIN(a5)
	clr.w -(sp)
	move.w #150,-(sp)
	move.w #80,-(sp)
	.word _GetPixel
	move.w (sp)+,d0
	lsr.w #8,d0			| a Boolean result is the high byte of its word
	and.w #1,d0
	move.w d0,G_RECORD + R_PXOUT(a5)

	| control: the same rectangle painted by the program itself reads black, so GetPixel sees the window's pixels
	pea rect_ink(pc)
	.word _PaintRect
	clr.w -(sp)
	move.w #20,-(sp)
	move.w #20,-(sp)
	.word _GetPixel
	move.w (sp)+,d0
	lsr.w #8,d0			| a Boolean result is the high byte of its word
	and.w #1,d0
	move.w d0,G_RECORD + R_PXCTL(a5)

	move.w #7,G_RECORD + R_STAGE(a5)
	move.l G_WIN(a5),-(sp)
	clr.l -(sp)
	.word _SetWindowPic
	clr.l -(sp)
	move.l G_WIN(a5),-(sp)
	.word _GetWindowPic
	move.l (sp)+,G_RECORD + R_GET2(a5)
	pea rect_pic(pc)
	.word _InvalRect
	PASSES 30, R_UPD2

	move.w #8,G_RECORD + R_STAGE(a5)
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
rect_pic:	.word 0, 0, 100, 200		| the frame of the picture (local)
rect_ink:	.word 10, 10, 50, 60		| the black rectangle in it (local)
title_w:	.byte 4
	.ascii "pixl"
	.even
result_name:	.byte 14
	.ascii "WINPIC1.result"
