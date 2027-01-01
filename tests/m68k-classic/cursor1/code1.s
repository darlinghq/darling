| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the cursor fixture: a window from (100,100) to (500,400) on the screen, black on the left and white on the
| right, with the cursor that KIND says set over it; then events for a minute.
	.include "cursor1.inc"
	.text
seg1_start:
	.word 0, 1
main:
	pea G_QD_THEPORT(a5)
	.word _InitGraf
	.word _InitFonts
	.word _InitWindows
	.word _InitMenus
	.word _TEInit
	clr.l -(sp)
	.word _InitDialogs
	clr.l -(sp)			| the WindowPtr result
	clr.l -(sp)			| no storage
	pea rect_window(pc)
	pea title(pc)
	move.w #0x0100,-(sp)		| visible
	move.w #2,-(sp)			| plainDBox
	move.l #-1,-(sp)		| in front
	clr.w -(sp)
	clr.l -(sp)
	.word _NewCWindow
	move.l (sp)+,d0
	move.l d0,-(sp)
	.word _SetPort
	.word _InitCursor
	pea rect_left(pc)
	.word _PaintRect
	pea rect_right(pc)
	.word _EraseRect

	.if KIND == 0
	lea memory_cursor(pc),a0
	move.l a0,-(sp)
	.word _SetCursor
	.endif
	.if KIND == 1
	clr.l -(sp)
	move.w #128,-(sp)
	.word _GetCursor
	move.l (sp)+,a0
	move.l (a0),-(sp)
	.word _SetCursor
	.endif
	.if KIND == 2
	clr.l -(sp)
	move.w #128,-(sp)
	.word _GetCCursor
	.word _SetCCursor		| takes the handle that GetCCursor left
	.endif

	move.w #119,d6
1:	subq.l #2,sp
	move.w #-1,-(sp)
	pea G_EVENT(a5)
	move.l #30,-(sp)
	clr.l -(sp)
	.word _WaitNextEvent
	addq.l #2,sp
	dbra d6,1b
	.word _ExitToShell

rect_window:	.word 100, 100, 400, 500
rect_left:	.word 0, 0, 300, 200
rect_right:	.word 0, 200, 300, 400
title:		.byte 0
	.even
memory_cursor:
	.word 0xFFFF, 0, 0, 0, 0, 0x07E0, 0x07E0, 0x07E0, 0x07E0, 0x07E0, 0x07E0, 0, 0, 0, 0, 0
	.word 0, 0, 0x3FFC, 0x3FFC, 0x3FFC, 0x3FFC, 0x3FFC, 0x3FFC, 0x3FFC, 0x3FFC, 0x3FFC, 0x3FFC, 0x3FFC, 0x3FFC, 0, 0
	.word 8, 8
