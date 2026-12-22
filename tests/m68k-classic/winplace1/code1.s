| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the window placement fixture winplace1, an application of Mac OS before Color QuickDraw that is aware of other programs (a SIZE
| resource with acceptSuspendResumeEvents), so its window is a window of the window system. It makes one modal dialog box window (dBoxProc) that is 360 points
| tall on a screen that is 480 points tall, with its content at global row 300, so that more than half of it is below the screen, and then moves
| it to global row 60 with MoveWindow (Inside Macintosh: Macintosh Toolbox Essentials, Window Manager, MoveWindow: the position is global),
| where all of it is on the screen. It fills the last 20 rows of its port black with QuickDraw, writes "WPL1.result" with the step word 1 and
| runs an event loop for about thirty seconds, so that drive.py can look at the window.
	.include "winplace1.inc"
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
	move.l a3,-(sp)
	.word _SetPort
	pea rect_bar(pc)
	pea G_QD_BLACK(a5)
	.word _FillRect
	move.w #1,G_RECORD + R_STEP(a5)
	bsr write_result
	bsr wait
	move.w #2,G_RECORD + R_STEP(a5)
	bsr write_result
	.word _ExitToShell

| runs the event loop for about thirty seconds
wait:
	clr.l -(sp)
	.word _TickCount
	move.l (sp)+,d4
	add.l #1800,d4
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
rect_doc:	.word 300, 40, 660, 300		| top, left, bottom, right (global): 360 points tall, 260 wide, mostly below the screen
rect_bar:	.word 340, 0, 360, 260		| local: the last 20 rows
title_doc:	.byte 9
	.ascii "winplace1"
	.even
result_name:	.byte 11
	.ascii "WPL1.result"
