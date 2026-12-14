| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the huge window fixture hugewin1, an application of Mac OS before Color QuickDraw that is aware of other programs (a SIZE resource with
| acceptSuspendResumeEvents), so its window is a window of the window system. It makes a plain window (plainDBox) whose rectangle is -8000, -8000,
| 8000, 8000, which a program of the time makes to be sure to cover every screen of the Mac, and draws nothing in it. It runs its event loop for a
| few seconds, then writes a black bar straight into the screen's memory (qd.screenBits.baseAddr; rows 100 to 139, bytes 16 to 25 of each row:
| x 128 to 207), writes "HWN1.result" with the window's portRect and port bounds, and waits so that drive.py can look at the host's screen: on a
| Mac the window's pixels are in the screen's memory, so the bar written after the window was painted shows over it.
	.include "hugewin1.inc"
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
	| the window that covers every screen
	clr.l -(sp)
	clr.l -(sp)
	pea rect_huge(pc)
	pea title(pc)
	move.w #0x0100,-(sp)		| visible
	move.w #2,-(sp)			| plainDBox
	move.l #-1,-(sp)		| in front
	clr.w -(sp)
	clr.l -(sp)
	.word _NewWindow
	move.l (sp)+,a3
	move.l a3,d0
	beq.s 1f
	move.w #1,G_RECORD + R_WINPTR(a5)
	move.l 16(a3),G_RECORD + R_BOUNDS(a5)		| portRect
	move.l 20(a3),G_RECORD + R_BOUNDS + 4(a5)
	move.l 8(a3),G_RECORD + R_PBOUNDS(a5)		| portBits.bounds
	move.l 12(a3),G_RECORD + R_PBOUNDS + 4(a5)
1:	| a small window, partly off the screen: on a Mac every window's pixels are the screen's, so its port has the screen's rectangle
	| for the bounds of its BitMap whatever the size of the window
	clr.l -(sp)
	clr.l -(sp)
	pea rect_small(pc)
	pea title_small(pc)
	move.w #0x0100,-(sp)		| visible
	move.w #2,-(sp)			| plainDBox
	move.l #-1,-(sp)		| in front
	clr.w -(sp)
	clr.l -(sp)
	.word _NewWindow
	move.l (sp)+,a4
	move.l a4,d0
	beq.s 2f
	move.l 16(a4),G_RECORD + R_SBOUNDS(a5)		| portRect
	move.l 20(a4),G_RECORD + R_SBOUNDS + 4(a5)
	move.l 8(a4),G_RECORD + R_SPBOUNDS(a5)		| portBits.bounds
	move.l 12(a4),G_RECORD + R_SPBOUNDS + 4(a5)
2:	moveq #120,d5			| about two seconds of events: the window is on the screen and has been painted
	bsr wait_n
	| the bar, written straight into the screen's memory
	move.l G_QD_SCREENBITS(a5),a0
	moveq #0,d1
	move.w G_QD_SCREENBITS + 4(a5),d1
	and.w #0x3FFF,d1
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
	move.l #HOLD_TICKS,d5
	bsr wait_n
	move.w #2,G_RECORD + R_STEP(a5)
	bsr write_result
	.word _ExitToShell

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
rect_huge:	.word -8000, -8000, 8000, 8000	| top, left, bottom, right (global)
title:		.byte 7
	.ascii "hugewin"
	.even
rect_small:	.word -50, -50, 50, 50		| top, left, bottom, right (global)
title_small:	.byte 5
	.ascii "small"
	.even
result_name:	.byte 11
	.ascii "HWN1.result"
