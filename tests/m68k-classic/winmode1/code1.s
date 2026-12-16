| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the window mode fixture winmode1, an application of Mac OS before Color QuickDraw that is aware of other programs (a SIZE resource with
| acceptSuspendResumeEvents), so each of its windows is a window of the window system and the screen is not its own. It makes a document window and a
| second window that is not visible (NewWindow with visible FALSE) and draws in it; the second window must not appear until the application shows it
| (Inside Macintosh volume I, Window Manager: NewWindow, ShowWindow). The application writes "WMD1.result" while it waits, with the step word, and runs an
| event loop for about eight seconds before each step so that drive.py can look at the screen.
	.include "winmode1.inc"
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
	| the window that is not shown
	clr.l -(sp)
	clr.l -(sp)
	pea rect_hid(pc)
	pea title_hid(pc)
	clr.w -(sp)			| not visible
	clr.w -(sp)			| documentProc
	move.l #-1,-(sp)		| in front
	clr.w -(sp)
	clr.l -(sp)
	.word _NewWindow
	move.l (sp)+,a4
	| it draws in the window that is not shown
	move.l a4,-(sp)
	.word _SetPort
	pea rect_all(pc)
	.word _EraseRect
	pea rect_black(pc)
	.word _PaintRect
	move.w #1,G_RECORD + R_STEP(a5)
	bsr write_result
	bsr wait
	move.l a4,-(sp)
	.word _ShowWindow
	move.w #2,G_RECORD + R_STEP(a5)
	bsr write_result
	bsr wait
	move.w #3,G_RECORD + R_STEP(a5)
	bsr write_result
	.word _ExitToShell

| runs the event loop for about eight seconds
wait:
	clr.l -(sp)
	.word _TickCount
	move.l (sp)+,d4
	add.l #480,d4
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
rect_hid:	.word 60, 340, 160, 440
rect_all:	.word 0, 0, 200, 300
rect_black:	.word 10, 10, 60, 60
title_doc:	.byte 8
	.ascii "winmode1"
title_hid:	.byte 7
	.ascii "hiddenw"
	.even
result_name:	.byte 11
	.ascii "WMD1.result"
