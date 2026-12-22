| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the idle fixture. Starts the Toolbox, then asks for events PASSES times with WaitNextEvent and a sleep of SLEEP_TICKS
| ticks, drawing nothing, and calls _ExitToShell. A program that waits like this has nothing to do for most of the time (Inside
| Macintosh: Macintosh Toolbox Essentials, Event Manager, WaitNextEvent: the sleep is how long it can give up the processor).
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
	subq.l #2,sp			| the Boolean result
	move.w #-1,-(sp)		| everyEvent
	pea G_EVENT(a5)
	move.l #SLEEP_TICKS,-(sp)
	clr.l -(sp)			| no mouse region
	.word _WaitNextEvent
	addq.l #2,sp
	dbra d6,wait_loop
	.word _ExitToShell
