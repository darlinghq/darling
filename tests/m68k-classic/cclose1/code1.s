| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the classic screen close fixture cclose1, a 24-bit application. It makes a window, creates the file "CCLS1.ready", and
| runs an event loop. When it gets the quit Apple event (a high-level event of class 'aevt' and ID 'quit', which the Finder sends a
| program to ask it to quit), it creates "CCLS1.quit" and calls ExitToShell if HANDLE is 1; if HANDLE is 0 it ignores every event, as a
| program does that has no Quit handler. A program that is ignoring Apple events stays in the loop until the process is ended.
	.include "cclose1.inc"
	.ifndef HANDLE
	.set HANDLE, 1
	.endif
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

	clr.l -(sp)
	clr.l -(sp)			| storage: in the application's heap
	pea rect(pc)
	pea title(pc)
	move.w #0x0100,-(sp)		| visible
	clr.w -(sp)			| documentProc
	move.l #-1,-(sp)		| in front
	clr.w -(sp)			| no close box
	clr.l -(sp)
	.word _NewWindow
	move.l (sp)+,d7
	move.l d7,-(sp)
	.word _SetPort
	move.l d7,a0
	pea PORT_RECT(a0)
	.word _PaintRect

	lea ready_name(pc),a1
	bsr write_file

loop:
	subq.l #2,sp
	move.w #-1,-(sp)
	pea G_EVENT(a5)
	move.l #6,-(sp)
	clr.l -(sp)
	.word _WaitNextEvent
	addq.l #2,sp
	cmp.w #HIGH_LEVEL_EVENT,G_EVENT + EV_WHAT(a5)
	bne.s loop
	cmp.l #AEVT,G_EVENT + EV_MESSAGE(a5)
	bne.s loop
	cmp.l #QUIT,G_EVENT + EV_WHERE(a5)
	bne.s loop
	.if HANDLE
	lea quit_name(pc),a1
	bsr write_file
	.word _ExitToShell
	.endif
	bra.s loop

| Creates the file whose name (a Pascal string) is at a1 and writes the record's first four bytes to it
write_file:
	lea G_PB(a5),a0
	moveq #PB_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l a1,G_PB + IO_NAMEPTR(a5)
	lea G_PB(a5),a0
	.word _HCreate
	tst.w d0
	beq.s 10f
	cmp.w #DUP_FN_ERR,d0
	bne.s 20f
10:	move.b #FS_WR_PERM,G_PB + IO_PERMSSN(a5)
	lea G_PB(a5),a0
	.word _HOpen
	tst.w d0
	bne.s 20f
	lea G_RECORD(a5),a0
	move.l a0,G_PB + IO_BUFFER(a5)
	move.l #4,G_PB + IO_REQCOUNT(a5)
	move.w #FS_FROM_START,G_PB + IO_POSMODE(a5)
	clr.l G_PB + IO_POSOFFSET(a5)
	lea G_PB(a5),a0
	.word _Write
	lea G_PB(a5),a0
	.word _Close
20:	rts

	.even
rect:		.word 80, 100, 220, 300		| top, left, bottom, right (global)
title:		.byte 5
	.ascii "close"
	.even
ready_name:	.byte 11
	.ascii "CCLS1.ready"
	.even
quit_name:	.byte 10
	.ascii "CCLS1.quit"
	.even
