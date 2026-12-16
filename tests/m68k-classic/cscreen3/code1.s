| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the classic screen menu bar fixture cscreen3, a 24-bit application (Inside Macintosh volume I, Menu Manager). It makes the
| menus File (ID 128: Open, Close, a disabled Gone, Quit with the key Q) and Edit (ID 129: Undo), draws the menu bar, records MBarHeight
| and FindWindow at (5, 30) and writes the record and the screen's pixels to CSCR3.m1. Then, for HOLD_PASSES passes of 6 ticks or until
| one, it waits for a mouse-down in the menu bar and calls MenuSelect for it (CSCR3.m2), FlashMenuBar(0) (CSCR3.m3), FlashMenuBar(0)
| again, HiliteMenu(0) and MenuKey('q') (CSCR3.m4).
	.include "cscreen3.inc"
	.text
seg1_start:
	.word 0, 1

	| NewMenu(id, title), AppendMenu(it, items), InsertMenu(it, 0)
	.macro MENU id, title, items
	clr.l -(sp)
	move.w #\id,-(sp)
	pea \title(pc)
	.word _NewMenu
	move.l (sp),a2
	move.l a2,-(sp)
	pea \items(pc)
	.word _AppendMenu
	clr.w -(sp)
	.word _InsertMenu
	.endm

	.macro SNAP name, stage
	move.w #\stage,G_R + R_STAGE(a5)
	lea \name(pc),a1
	bsr write_file
	.endm

main:
	lea G_WIN(a5),a0
	move.w #(G_R + R_SIZE - G_WIN) / 4 - 1,d0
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

	move.w #1,G_R + R_STAGE(a5)
	MENU 128, title_file, items_file
	MENU 129, title_edit, items_edit
	.word _DrawMenuBar
	move.w LM_MBarHeight,G_R + R_MBAR(a5)
	clr.w -(sp)
	move.l #0x0005001E,-(sp)		| the point (5, 30)
	pea G_WIN(a5)
	.word _FindWindow
	move.w (sp)+,G_R + R_FIND(a5)
	move.w #SETTLE_PASSES,d6
	moveq #1,d5
	bsr pass_loop
	lea G_QD_SCREENBITS(a5),a0
	lea G_R + R_SB(a5),a1
	moveq #13,d0
1:	move.b (a0)+,(a1)+
	dbra d0,1b
	SNAP name_m1, 2

	| a mouse-down in the menu bar, then MenuSelect
	move.w #HOLD_PASSES,d6
	beq 9f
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
	clr.w -(sp)
	move.l G_EVENT + 10(a5),-(sp)
	pea G_WIN(a5)
	.word _FindWindow
	move.w (sp)+,d0
	cmp.w #IN_MENU_BAR,d0
	bne 2f
	addq.w #1,G_R + R_DOWNS(a5)
	clr.l -(sp)
	move.l G_EVENT + 10(a5),-(sp)
	.word _MenuSelect
	move.l (sp)+,G_R + R_SELECT(a5)
	bra 9f
2:	subq.w #1,d6
	bne 1b
9:	SNAP name_m2, 3

	clr.w -(sp)
	.word _FlashMenuBar
	SNAP name_m3, 4
	clr.w -(sp)
	.word _FlashMenuBar
	clr.w -(sp)
	.word _HiliteMenu
	clr.l -(sp)
	move.w #0x71,-(sp)		| 'q', as a key-down without Shift gives it
	.word _MenuKey
	move.l (sp)+,G_R + R_KEY(a5)
	clr.w -(sp)
	.word _HiliteMenu
	move.w #SETTLE_PASSES,d6
	moveq #1,d5
	bsr pass_loop
	SNAP name_m4, 5
	.word _ExitToShell

| d6 passes of the event loop of d5 ticks
pass_loop:
	clr.w -(sp)
	move.w #-1,-(sp)
	pea G_EVENT(a5)
	move.l d5,-(sp)
	clr.l -(sp)
	.word _WaitNextEvent
	addq.l #2,sp
	subq.w #1,d6
	bne pass_loop
	rts

| Writes the record and the screen's pixels after it to the file named by a1
write_file:
	move.l a1,-(sp)
	bsr clear_pb
	move.l (sp),G_PB + IO_NAMEPTR(a5)
	lea G_PB(a5),a0
	.word _HCreate
	move.l (sp)+,a1
	tst.w d0
	beq 10f
	cmp.w #DUP_FN_ERR,d0
	bne 20f
10:	bsr clear_pb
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
	move.l G_QD_SCREENBITS(a5),G_PB + IO_BUFFER(a5)
	moveq #0,d0
	move.w G_QD_SCREENBITS + 4(a5),d0
	and.w #0x3FFF,d0
	move.w G_QD_SCREENBITS + 10(a5),d1
	sub.w G_QD_SCREENBITS + 6(a5),d1
	mulu d1,d0
	move.l d0,G_PB + IO_REQCOUNT(a5)
	move.w #FS_FROM_START,G_PB + IO_POSMODE(a5)
	move.l #R_SIZE,G_PB + IO_POSOFFSET(a5)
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
title_edit:	.byte 4
	.ascii "Edit"
	.even
items_edit:	.byte 6
	.ascii "Undo/Z"
	.even
name_m1:	.byte 8
	.ascii "CSCR3.m1"
	.even
name_m2:	.byte 8
	.ascii "CSCR3.m2"
	.even
name_m3:	.byte 8
	.ascii "CSCR3.m3"
	.even
name_m4:	.byte 8
	.ascii "CSCR3.m4"
