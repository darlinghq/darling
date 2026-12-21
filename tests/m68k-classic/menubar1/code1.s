| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the window-less menu bar fixture menubar1, an application that has no window (Inside Macintosh volume I, Menu Manager and
| Event Manager). It makes the menu File (ID 128: Open, Close, a disabled Gone, Quit), draws the menu bar and waits in WaitNextEvent for a
| mouse-down (HOLD_PASSES passes of 6 ticks). For the first one it records FindWindow's part, and for one in the menu bar it calls MenuSelect
| and records its result. The record goes to MBAR1.out.
	.include "menubar1.inc"
	.text
seg1_start:
	.word 0, 1

main:
	lea G_WIN(a5),a0
	move.w #(G_R + R_SIZE - G_WIN + 3) / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_R + R_MAGIC(a5)

	pea G_QD_THEPORT(a5)
	.word _InitGraf
	.word _InitFonts
	.word _InitWindows
	.word _InitMenus
	.word _TEInit
	clr.l -(sp)
	.word _InitDialogs

	clr.l -(sp)
	move.w #128,-(sp)
	pea title_file(pc)
	.word _NewMenu
	move.l (sp),a2
	move.l a2,-(sp)
	pea items_file(pc)
	.word _AppendMenu
	clr.w -(sp)
	.word _InsertMenu
	.word _DrawMenuBar
	move.w #1,G_R + R_STAGE(a5)
	bsr write_file

	move.w #HOLD_PASSES,d6
1:	clr.w -(sp)
	move.w #-1,-(sp)
	pea G_EVENT(a5)
	moveq #6,d0
	move.l d0,-(sp)
	clr.l -(sp)
	.word _WaitNextEvent
	move.w (sp)+,d0
	tst.w d0
	beq 2f
	cmp.w #MOUSE_DOWN,G_EVENT(a5)
	bne 2f
	addq.w #1,G_R + R_DOWNS(a5)
	clr.w -(sp)
	move.l G_EVENT + 10(a5),-(sp)
	pea G_WIN(a5)
	.word _FindWindow
	move.w (sp)+,d0
	cmp.w #2,G_R + R_STAGE(a5)
	bge 3f
	move.w d0,G_R + R_FIND(a5)
	move.l G_EVENT + 10(a5),G_R + R_WHERE(a5)
	move.w #2,G_R + R_STAGE(a5)
3:	cmp.w #1,d0			| inMenuBar
	bne 2f
	clr.l -(sp)
	move.l G_EVENT + 10(a5),-(sp)
	.word _MenuSelect
	move.l (sp)+,G_R + R_SELECT(a5)
	move.w #3,G_R + R_STAGE(a5)
	clr.w -(sp)
	.word _HiliteMenu
	bsr write_file
	.word _ExitToShell
2:	subq.w #1,d6
	bne 1b
	bsr write_file
	.word _ExitToShell

| Writes the record to the file MBAR1.out
write_file:
	bsr clear_pb
	lea name_out(pc),a1
	move.l a1,G_PB + IO_NAMEPTR(a5)
	lea G_PB(a5),a0
	.word _HCreate
	bsr clear_pb
	lea name_out(pc),a1
	move.l a1,G_PB + IO_NAMEPTR(a5)
	move.b #FS_WR_PERM,G_PB + IO_PERMSSN(a5)
	lea G_PB(a5),a0
	.word _HOpen
	tst.w d0
	bne 20f
	lea G_R(a5),a0
	move.l a0,G_PB + IO_BUFFER(a5)
	move.l #R_SIZE,G_PB + IO_REQCOUNT(a5)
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

	.even
title_file:	.byte 4
	.ascii "File"
	.even
items_file:	.byte 23
	.ascii "Open;Close;(Gone;Quit/Q"
	.even
name_out:	.byte 9
	.ascii "MBAR1.out"
	.even
