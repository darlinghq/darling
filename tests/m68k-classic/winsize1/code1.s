| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the windowed screen size fixture winsize1, a 24-bit application whose SIZE resource accepts suspend and resume events, so
| that its windows are windows of the window system. A program of the time reads the size of the screen from qd.screenBits, from the main
| device (gdRect and its pixel map) and from the low-memory globals ScrnBase and ScreenRow, and puts its windows relative to the screen's
| bounds. This one records all of those, makes a window in the lower right of qd.screenBits.bounds (220 by 100, 20 points in from the corner)
| and records the global position of its origin, lets the event loop run so that the window is on the screen, and writes the record to the file
| "WSZ1.result". Then it waits for events for HOLD_PASSES passes of 6 ticks so that the windows of the window system can be looked at.
	.include "winsize1.inc"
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

	| the screen as the program finds it
	move.w #1,G_RECORD + R_STAGE(a5)
	lea G_QD_SCREENBITS(a5),a0
	lea G_RECORD + R_SB(a5),a1
	moveq #13,d0
1:	move.b (a0)+,(a1)+
	dbra d0,1b
	move.w LM_ScreenRow,G_RECORD + R_ROW(a5)
	move.l LM_ScrnBase,G_RECORD + R_BASE(a5)
	subq.w #4,sp
	.word _GetMainDevice
	move.l (sp)+,G_GD(a5)
	move.l G_GD(a5),a0
	move.l (a0),a0			| the GDevice record
	move.l GD_RECT(a0),G_RECORD + R_GDRECT(a5)
	move.l GD_RECT + 4(a0),G_RECORD + R_GDRECT + 4(a5)
	move.l GD_PMAP(a0),a0		| gdPMap, a handle
	move.l (a0),a0			| the pixel map
	move.w 4(a0),d0
	and.w #0x3FFF,d0
	move.w d0,G_RECORD + R_PMROW(a5)
	move.l (a0),G_RECORD + R_PMBASE(a5)
	move.l 6(a0),G_RECORD + R_PMBOUNDS(a5)
	move.l 10(a0),G_RECORD + R_PMBOUNDS + 4(a5)

	| a window in the lower right of the screen: top, left, bottom, right
	move.w #2,G_RECORD + R_STAGE(a5)
	move.w G_QD_SCREENBITS + 10(a5),d0	| bounds.bottom
	move.w G_QD_SCREENBITS + 12(a5),d1	| bounds.right
	lea G_RECT(a5),a0
	move.w d0,d2
	sub.w #120,d2
	move.w d2,(a0)
	move.w d1,d2
	sub.w #240,d2
	move.w d2,2(a0)
	sub.w #20,d0
	move.w d0,4(a0)
	sub.w #20,d1
	move.w d1,6(a0)
	move.l (a0),G_RECORD + R_WINRECT(a5)
	move.l 4(a0),G_RECORD + R_WINRECT + 4(a5)
	clr.l -(sp)
	clr.l -(sp)			| storage: in the application's heap
	pea G_RECT(a5)
	pea title(pc)
	move.w #0x0100,-(sp)		| visible
	clr.w -(sp)			| documentProc
	move.l #-1,-(sp)		| in front of all the windows
	clr.w -(sp)			| no close box
	clr.l -(sp)
	.word _NewWindow
	move.l (sp)+,G_WIN(a5)
	move.l G_WIN(a5),-(sp)
	.word _SetPort
	clr.l G_PT(a5)
	pea G_PT(a5)
	.word _LocalToGlobal
	move.l G_PT(a5),G_RECORD + R_WINGLOBAL(a5)

	| let the event loop run, so that the window is on the screen
	move.w #3,G_RECORD + R_STAGE(a5)
	move.w #SETTLE_PASSES,d6
settle_loop:
	moveq #1,d5
	bsr one_pass
	subq.w #1,d6
	bne.s settle_loop

	move.w #4,G_RECORD + R_STAGE(a5)
	bsr write_result

	move.w #HOLD_PASSES,d6
	beq.s done
hold_loop:
	moveq #6,d5
	bsr one_pass
	subq.w #1,d6
	bne.s hold_loop
done:
	.word _ExitToShell

| One pass of the event loop: WaitNextEvent(everyEvent, ..., d5 ticks, NIL)
one_pass:
	subq.l #2,sp
	move.w #-1,-(sp)
	pea G_EVENT(a5)
	move.l d5,-(sp)
	clr.l -(sp)
	.word _WaitNextEvent
	addq.l #2,sp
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
title:		.byte 7
	.ascii "winsize"
	.even
result_name:	.byte 11
	.ascii "WSZ1.result"
