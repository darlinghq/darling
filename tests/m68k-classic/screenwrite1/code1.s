| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the screen writes fixture screenwrite1, an application of Mac OS before Color QuickDraw that is aware of other programs (a SIZE resource
| with acceptSuspendResumeEvents), so its window is a window of the window system and the screen is not its own. It makes a document window, then
| writes a black bar straight into the screen's memory (qd.screenBits.baseAddr) over the window; on a Mac the window's pixels are in that memory, so the
| bar shows over the window (Inside Macintosh: Imaging With QuickDraw, "GrafPort": the portBits of a window is the screen's BitMap). A second window
| is in front of the first over part of the bar. Then the window in front is hidden, and the program draws in the first window with QuickDraw (EraseRect). It writes "SWR1.result" while it waits, with the step word, and runs an event
| loop for about eight seconds before each step so that drive.py can look at the screen.
	.include "screenwrite1.inc"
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
	| the document window
	clr.l -(sp)
	clr.l -(sp)
	pea rect_doc(pc)
	pea title_doc(pc)
	move.w #0x0100,-(sp)		| visible
	clr.w -(sp)			| documentProc
	move.l #-1,-(sp)		| in front
	clr.w -(sp)
	clr.l -(sp)
	.word _NewWindow
	move.l (sp)+,a3
	| a second window in front of it, over part of it
	clr.l -(sp)
	clr.l -(sp)
	pea rect_front(pc)
	pea title_front(pc)
	move.w #0x0100,-(sp)		| visible
	clr.w -(sp)			| documentProc
	move.l #-1,-(sp)		| in front
	clr.w -(sp)
	clr.l -(sp)
	.word _NewWindow
	move.l (sp)+,a4
	bsr.w wait_short
	| the bar, written straight into the screen's memory: rows 100 to 139, bytes 16 to 25 of each row (x 128 to 207): the first 22
	| pixels are over the window behind, the rest over the one in front
	move.l G_QD_SCREENBITS(a5),a0
	moveq #0,d1
	move.w G_QD_SCREENBITS + 4(a5),d1
	move.l d1,d2
	mulu.w #100,d2
	add.l d2,a0
	add.l #16,a0
	moveq #39,d3
2:	move.l a0,a1
	moveq #9,d0
3:	move.b #0xFF,(a1)+
	dbra d0,3b
	add.l d1,a0
	dbra d3,2b
	move.w #1,G_RECORD + R_STEP(a5)
	bsr write_result
	bsr wait
	| the window in front goes away: what it covered of the window behind shows, and the bar was not written to that
	move.l a4,-(sp)
	.word _HideWindow
	move.w #2,G_RECORD + R_STEP(a5)
	bsr write_result
	bsr wait
	| it draws in the window behind: the bar is gone there
	move.l a3,-(sp)
	.word _SetPort
	pea rect_local(pc)
	.word _EraseRect
	move.w #3,G_RECORD + R_STEP(a5)
	bsr write_result
	bsr wait
	| screen memory written, then QuickDraw drawn over it at once (no event call between): the later call comes later in time, so it is
	| what shows. A bar of 64 x 20 pixels (global rows 200 to 219) and the left half of it erased.
	move.w #200,d6
	moveq #19,d7
	bsr screen_bar
	pea rect_erase_half(pc)
	.word _EraseRect
	move.w #4,G_RECORD + R_STEP(a5)
	bsr write_result
	bsr wait
	| the same with text: a bar (global rows 230 to 249), then a string drawn over it at once; the box of the text is its background color
	pea rect_all(pc)
	.word _EraseRect
	move.w #230,d6
	moveq #19,d7
	bsr screen_bar
	clr.w -(sp)			| srcCopy: the text has a background of its own
	.word _TextMode
	move.w #28,-(sp)
	move.w #184,-(sp)
	.word _MoveTo
	pea string_text(pc)
	.word _DrawString
	move.w #5,G_RECORD + R_STEP(a5)
	bsr write_result
	bsr wait
	| the other order: QuickDraw first (a gray pattern over 64 x 20 pixels at global rows 80 to 99), then the program writes a black bar over
	| the same pixels: the write is the later, so the whole area is black
	pea rect_all(pc)
	.word _EraseRect
	pea rect_gray(pc)
	pea G_QD_GRAY(a5)
	.word _FillRect
	move.w #80,d6
	moveq #19,d7
	bsr screen_bar
	move.w #6,G_RECORD + R_STEP(a5)
	bsr write_result
	bsr wait
	move.w #7,G_RECORD + R_STEP(a5)
	bsr write_result
	.word _ExitToShell

| writes black (0xFF) into the screen's memory: d7 + 1 rows from the global row d6, in each the bytes 8 to 15 (pixels 64 to 127)
screen_bar:
	move.l G_QD_SCREENBITS(a5),a0
	moveq #0,d1
	move.w G_QD_SCREENBITS + 4(a5),d1
	move.l d1,d2
	mulu.w d6,d2
	add.l d2,a0
	add.l #8,a0
1:	move.l a0,a1
	moveq #7,d0
2:	move.b #0xFF,(a1)+
	dbra d0,2b
	add.l d1,a0
	dbra d7,1b
	rts

| runs the event loop for about two seconds
wait_short:
	moveq #120,d5
	bra.s wait_n
| runs the event loop for about eight seconds
wait:
	move.l #480,d5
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
rect_doc:	.word 60, 40, 260, 300		| top, left, bottom, right (global)
rect_front:	.word 100, 150, 220, 350
rect_local:	.word 0, 0, 200, 260
rect_all:	.word 0, 0, 200, 260
rect_erase_half:	.word 140, 24, 160, 56	| local: the left half of the bar at global rows 200 to 219 (the window's top left is at 60, 40)
rect_gray:	.word 20, 24, 40, 88
title_doc:	.byte 12
	.ascii "screenwrite1"
title_front:	.byte 8
	.ascii "frontwin"
string_text:	.byte 6
	.ascii "HELLOW"
	.even
result_name:	.byte 11
	.ascii "SWR1.result"
