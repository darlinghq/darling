| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the idle fixture. Starts the Toolbox, then asks for events PASSES times with WaitNextEvent and a sleep of SLEEP_TICKS
| ticks, drawing nothing, and calls _ExitToShell. A program that waits like this has nothing to do for most of the time (Inside
| Macintosh: Macintosh Toolbox Essentials, Event Manager, WaitNextEvent: the sleep is how long it can give up the processor). With POLLS
| not 0 it also calls GetMouse, PtInRect, FrontWindow and SetCursor POLLS times before each WaitNextEvent, as a program that tracks the
| mouse while it waits does: calls that do not draw and do not touch the pixels of the screen.
	.include "idle1.inc"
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

	move.w #PASSES - 1,d6
wait_loop:
	.if POLLS
	move.w #POLLS - 1,d5
poll_loop:
	pea G_POINT(a5)
	.word _GetMouse
	subq.l #2,sp			| the Boolean result
	move.l G_POINT(a5),-(sp)
	pea G_RECT(a5)
	.word _PtInRect
	addq.l #2,sp
	clr.l -(sp)			| the WindowPtr result
	.word _FrontWindow
	addq.l #4,sp
	pea G_QD_ARROW(a5)
	.word _SetCursor
	dbra d5,poll_loop
	.endif
	subq.l #2,sp			| the Boolean result
	move.w #-1,-(sp)		| everyEvent
	pea G_EVENT(a5)
	move.l #SLEEP_TICKS,-(sp)
	clr.l -(sp)			| no mouse region
	.word _WaitNextEvent
	addq.l #2,sp
	dbra d6,wait_loop
	.word _ExitToShell
