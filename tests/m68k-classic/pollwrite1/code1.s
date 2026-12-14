| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the poll and write fixture pollwrite1, an application of Mac OS before Color QuickDraw that is aware of other programs (a SIZE
| resource with acceptSuspendResumeEvents), so its window is a window of the window system. It makes a plain window as large as the main screen,
| runs its event loop for about two seconds so that the window is painted, and then runs the frames of a game that has no event loop: for
| HOLD_TICKS ticks it writes a black bar straight into the screen's memory (qd.screenBits.baseAddr; 40 rows from row 100) whose place moves
| eight pixels every tenth of a second, and between the frames it only reads the keyboard with GetKeys and the time with TickCount; it asks
| for no event. On a Mac what is written to the screen's memory is on the screen at once, so the bar moves on it. It writes "PWR1.result"
| when it starts the frames and when it ends, so that drive.py can look at the host's screen meanwhile.
	.include "pollwrite1.inc"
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
	| a plain window as large as the main screen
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
1:	moveq #120,d5			| about two seconds of events: the window is on the screen and has been painted
	bsr wait_n
	move.w #1,G_RECORD + R_STEP(a5)
	bsr write_result
	| the frames: no event call from here on
	clr.l -(sp)
	.word _TickCount
	move.l (sp)+,d5			| the start
	move.l d5,d4
	add.l #HOLD_TICKS,d4		| the end
	moveq #-1,d6			| the step of the bar that is on the screen
frame:
	clr.l -(sp)
	.word _TickCount
	move.l (sp)+,d0
	cmp.l d4,d0
	bhs.s frames_done
	sub.l d5,d0
	divu.w #6,d0			| the step: ticks / 6 (a tenth of a second) modulo 50
	and.l #0xFFFF,d0
	divu.w #50,d0
	swap d0
	and.l #0xFFFF,d0
	cmp.w d6,d0
	beq.s 1f
	move.w d0,d6
	bsr draw_bar
	addq.l #1,G_RECORD + R_DRAWS(a5)
1:	pea G_KEYS(a5)
	.word _GetKeys
	bra.s frame
frames_done:
	move.w #2,G_RECORD + R_STEP(a5)
	bsr write_result
	.word _ExitToShell

| The bar of step d6: the 40 rows from row 100 of the screen are cleared (white), then 10 bytes of ones (80 pixels at 1 bit) are written from
| byte 2 + d6 of each row.
draw_bar:
	move.l G_QD_SCREENBITS(a5),a0
	moveq #0,d1
	move.w G_QD_SCREENBITS + 4(a5),d1
	and.w #0x3FFF,d1
	move.l d1,d2
	mulu.w #100,d2
	add.l d2,a0
	moveq #0,d7
	move.w d6,d7
	addq.w #2,d7			| the first byte of the bar
	moveq #39,d3
1:	move.l a0,a1
	move.w d1,d0
	subq.w #1,d0
2:	clr.b (a1)+
	dbra d0,2b
	move.l a0,a1
	add.l d7,a1
	moveq #9,d0
3:	move.b #0xFF,(a1)+
	dbra d0,3b
	add.l d1,a0
	dbra d3,1b
	rts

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
title:		.byte 9
	.ascii "pollwrite"
	.even
result_name:	.byte 11
	.ascii "PWR1.result"
