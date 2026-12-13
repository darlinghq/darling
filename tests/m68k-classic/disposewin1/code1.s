| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the disposed window fixture disposewin1, an application of Mac OS before Color QuickDraw that is aware of other programs (a SIZE
| resource with acceptSuspendResumeEvents), so its windows are windows of the window system. It makes a large black window without a title bar
| (plainDBox), then a small white document window in front of it, and waits; then it disposes of the large window and waits again. The window system must not
| keep showing the large window: the small one has to be what is on the screen where they overlapped. It writes "DSW1.result" with the step word.
	.include "disposewin1.inc"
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
	| the large window, without a title bar: black
	clr.l -(sp)
	clr.l -(sp)
	pea rect_big(pc)
	pea title_big(pc)
	move.w #0x0100,-(sp)		| visible
	move.w #2,-(sp)			| plainDBox
	move.l #-1,-(sp)		| in front
	clr.w -(sp)
	clr.l -(sp)
	.word _NewWindow
	move.l (sp)+,a3
	move.l a3,-(sp)
	.word _SetPort
	pea rect_big_local(pc)
	.word _PaintRect
	| the small window, in front of it
	clr.l -(sp)
	clr.l -(sp)
	pea rect_small(pc)
	pea title_small(pc)
	move.w #0x0100,-(sp)		| visible
	clr.w -(sp)			| documentProc
	move.l #-1,-(sp)		| in front
	clr.w -(sp)
	clr.l -(sp)
	.word _NewWindow
	move.l (sp)+,a4
	bsr wait_short
	move.w #1,G_RECORD + R_STEP(a5)
	bsr write_result
	bsr wait
	| the large window is disposed of
	move.l a3,-(sp)
	.word _DisposeWindow
	move.w #2,G_RECORD + R_STEP(a5)
	bsr write_result
	bsr wait
	move.w #3,G_RECORD + R_STEP(a5)
	bsr write_result
	.word _ExitToShell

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
rect_big:	.word 40, 0, 1000, 1900		| top, left, bottom, right (global)
rect_big_local:	.word 0, 0, 960, 1900
rect_small:	.word 200, 300, 400, 700
title_big:	.byte 6
	.ascii "bigwin"
title_small:	.byte 8
	.ascii "smallwin"
	.even
result_name:	.byte 11
	.ascii "DSW1.result"
