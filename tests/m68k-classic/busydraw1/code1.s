| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the busy drawing fixture busydraw1, an application of Mac OS before Color QuickDraw that owns the screen (its SIZE resource
| does not have acceptSuspendResumeEvents), so it gets the classic screen. It makes a plain window as large as the screen, runs its event loop
| for about two seconds so that the window is painted, and then works for HOLD_TICKS ticks without asking for any event and without
| TickCount: it draws a black bar of 80 x 40 pixels with QuickDraw (PaintRect, EraseRect) whose place moves eight pixels every tenth of a
| second, and between the frames reads the low-memory global Ticks and calls only a Toolbox routine that has nothing to do with events or
| the clock (SectRect), as a program that computes does. On a Mac what QuickDraw draws into a window is on the screen at once,
| so the bar moves on it. It writes "BSY1.result" when it starts the frames and when it ends, so that drive.py can look at the host's
| screen meanwhile.
	.include "busydraw1.inc"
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
	| a plain window as large as the screen of the program
	clr.l -(sp)
	clr.l -(sp)
	pea rect_win(pc)
	pea title(pc)
	move.w #0x0100,-(sp)		| visible
	move.w #2,-(sp)			| plainDBox
	move.l #-1,-(sp)		| in front
	clr.w -(sp)
	clr.l -(sp)
	.word _NewWindow
	move.l (sp)+,d0
	beq.s 1f
	move.w #1,G_RECORD + R_WINPTR(a5)
	move.l d0,-(sp)
	.word _SetPort
1:	moveq #120,d5			| about two seconds of events: the window is on the screen and has been painted
	bsr wait_n
	move.w #1,G_RECORD + R_STEP(a5)
	bsr write_result
	| the frames: no event call and no TickCount from here on
	move.l Ticks,d5			| the start
	move.l d5,d4
	add.l #HOLD_TICKS,d4		| the end
	moveq #-1,d6			| the step of the bar that is on the screen
	move.w #-1,G_OLDLEFT(a5)
frame:
	move.l Ticks,d0
	cmp.l d4,d0
	bhs.s frames_done
	sub.l d5,d0
	divu.w #6,d0			| the step: ticks / 6 (a tenth of a second) modulo 50
	and.l #0xFFFF,d0
	divu.w #50,d0
	swap d0
	and.l #0xFFFF,d0
	cmp.w d6,d0
	beq.s 2f
	move.w d0,d6
	bsr draw_bar
	addq.l #1,G_RECORD + R_DRAWS(a5)
	bra.s frame
2:	clr.w -(sp)
	pea G_RECT(a5)
	pea G_RECT(a5)
	pea G_RECT2(a5)
	.word _SectRect
	addq.l #2,sp
	bra.s frame
frames_done:
	move.w #2,G_RECORD + R_STEP(a5)
	bsr write_result
	.word _ExitToShell

| The bar of step d6: the 80 pixels from 16 + 8 * d6 of rows 100 to 140 of the window are painted black, then what is left of the bar
| before it is erased; so the window always shows one bar (88 pixels wide for a moment), wherever a picture of the screen is taken.
draw_bar:
	move.w d6,d0
	lsl.w #3,d0
	add.w #16,d0			| the new left edge
	lea G_RECT(a5),a0
	move.w #100,(a0)+		| top
	move.w d0,(a0)+			| left
	move.w #140,(a0)+		| bottom
	add.w #80,d0
	move.w d0,(a0)+			| right
	pea G_RECT(a5)
	.word _PaintRect
	move.w G_RECT + 2(a5),d0	| the new left edge
	move.w G_OLDLEFT(a5),d1		| the old one, -1 before the first bar
	move.w d0,G_OLDLEFT(a5)
	tst.w d1
	bmi.s 9f
	cmp.w d0,d1
	beq.s 9f
	move.w d1,d2
	add.w #80,d2			| the old right edge
	cmp.w d0,d1
	blt.s 1f
	| the old bar is to the right of the new one: from the new right edge (or the old left edge) to the old right edge
	move.w d0,d3
	add.w #80,d3
	cmp.w d1,d3
	bge.s 2f
	move.w d1,d3
2:	move.w d3,G_RECT + 2(a5)
	move.w d2,G_RECT + 6(a5)
	bra.s 3f
	| the old bar is to the left of the new one: from the old left edge to the new left edge (or the old right edge)
1:	move.w d1,G_RECT + 2(a5)
	cmp.w d0,d2
	ble.s 2f
	move.w d0,d2
2:	move.w d2,G_RECT + 6(a5)
3:	pea G_RECT(a5)
	.word _EraseRect
9:	rts

| runs the event loop for d5 ticks
wait_n:
	clr.l -(sp)
	.word _TickCount
	move.l (sp)+,d4
	add.l d5,d4
1:	clr.w -(sp)
	move.w #0xFFFF,-(sp)
	pea G_EVENT(a5)
	.word _GetNextEvent
	move.w (sp)+,d0
	clr.l -(sp)
	.word _TickCount
	move.l (sp)+,d0
	cmp.l d4,d0
	blt 1b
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
rect_win:	.word 0, 0, 480, 640		| top, left, bottom, right (global)
title:		.byte 8
	.ascii "busydraw"
	.even
result_name:	.byte 11
	.ascii "BSY1.result"
