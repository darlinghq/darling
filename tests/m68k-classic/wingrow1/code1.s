| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the window growth fixture wingrow1, an application of Mac OS before Color QuickDraw that is aware of other programs, so its window
| is a window of the window system. It makes a modal dialog box window (dBoxProc) 200 points tall, moves it with MoveWindow and makes it
| 360 points tall with SizeWindow (Inside Macintosh: Macintosh Toolbox Essentials, Window Manager), and at once, before it asks for any event,
| draws into the last 20 rows of its port, which the window did not have before: the left half black, the right half white. It writes
| "WPL1.result" with the step word 1 before it grows the window (and then waits four seconds, in which drive.py can stop the window manager),
| 2 half a second after it drew, and 3 at the end. It ignores update events, so that drive.py sees whether what it drew is shown.
	.include "wingrow1.inc"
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
	clr.l -(sp)			| the result
	clr.l -(sp)			| storage: the Window Manager's own
	pea rect_doc(pc)
	pea title_doc(pc)
	move.w #0x0100,-(sp)		| visible
	move.w #1,-(sp)			| dBoxProc, the plain dialog box (the Dialog Manager makes its dialogs with it)
	move.l #-1,-(sp)		| in front
	clr.w -(sp)
	clr.l -(sp)
	.word _NewWindow
	move.l (sp)+,a3
	move.l a3,-(sp)
	move.w #40,-(sp)		| hGlobal
	move.w #60,-(sp)		| vGlobal
	clr.w -(sp)			| not to the front
	.word _MoveWindow
	move.w #1,G_RECORD + R_STEP(a5)	| the window is up at its first size
	bsr write_result
	move.l #240,d3
	bsr wait
	move.l a3,-(sp)
	move.w #260,-(sp)		| width
	move.w #360,-(sp)		| height
	move.w #0x0100,-(sp)		| fUpdate
	.word _SizeWindow
	move.l a3,-(sp)
	.word _SetPort
	pea rect_left(pc)
	pea G_QD_BLACK(a5)
	.word _FillRect
	pea rect_right(pc)
	pea G_QD_WHITE(a5)
	.word _FillRect
	move.l #30,d3
	bsr wait			| the drawing goes to the window with the program's next request for events
	move.w #2,G_RECORD + R_STEP(a5)
	bsr write_result
	move.l #1800,d3
	bsr wait
	move.w #3,G_RECORD + R_STEP(a5)
	bsr write_result
	.word _ExitToShell

| runs the event loop for d3 ticks
wait:
	clr.l -(sp)
	.word _TickCount
	move.l (sp)+,d4
	add.l d3,d4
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
rect_doc:	.word 100, 40, 300, 300		| top, left, bottom, right (global): 200 points tall, 260 wide
rect_left:	.word 340, 0, 360, 130		| local: the last 20 rows, the left half
rect_right:	.word 340, 130, 360, 260
title_doc:	.byte 8
	.ascii "wingrow1"
	.even
result_name:	.byte 11
	.ascii "WPL1.result"
