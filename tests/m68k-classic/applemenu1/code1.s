| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the classic Apple menu fixture applemenu1, a 24-bit application. It makes its Apple menu as Inside Macintosh volume I
| (Menu Manager, "The Apple Menu") shows: NewMenu with the title of the apple character, AppendMenu with "About applemenu1..." and a
| disabled separator, AddResMenu with 'DRVR' for the desk accessories (there are none), then a File menu with Quit (of ID FILE_ID: 2, or
| 128, the ID of a Carbon application's Apple menu), and draws the menu bar. It reads the Apple menu back (CountMItems, GetItem of items
| 1 and 2), paints a window as large as the screen black and writes the record to APPLE.m1. Then, for HOLD_PASSES passes of 6 ticks or
| until one, it waits for a mouse-down in the menu bar and calls MenuSelect for it (run.sh looks at the menus that are down on the host's
| display while the mouse is held). Then APPLE.m2.
	.include "applemenu1.inc"
	.text
seg1_start:
	.word 0, 1

main:
	lea G_RECT(a5),a0
	move.w #(G_R + R_SIZE - G_RECT) / 4 - 1,d0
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

	| the Apple menu: NewMenu(1, apple); AppendMenu(m, items); AddResMenu(m, 'DRVR'); InsertMenu(m, 0)
	move.w #1,G_R + R_STAGE(a5)
	clr.l -(sp)
	move.w #1,-(sp)
	pea title_apple(pc)
	.word _NewMenu
	move.l (sp)+,G_APPLE(a5)
	beq 9f
	move.l G_APPLE(a5),-(sp)
	pea items_apple(pc)
	.word _AppendMenu
	move.l G_APPLE(a5),-(sp)
	move.l #DRVR_TYPE,-(sp)
	.word _AddResMenu
	move.l G_APPLE(a5),-(sp)
	clr.w -(sp)
	.word _InsertMenu
	| the File menu
	clr.l -(sp)
	move.w #FILE_ID,-(sp)
	pea title_file(pc)
	.word _NewMenu
	move.l (sp),a2
	move.l a2,-(sp)
	pea items_file(pc)
	.word _AppendMenu
	clr.w -(sp)
	.word _InsertMenu
	.word _DrawMenuBar

	| what the program reads back of its Apple menu
	move.w #2,G_R + R_STAGE(a5)
	clr.w -(sp)
	move.l G_APPLE(a5),-(sp)
	.word _CountMItems
	move.w (sp)+,G_R + R_COUNT(a5)
	move.l G_APPLE(a5),-(sp)
	move.w #1,-(sp)
	pea G_R + R_ITEM1(a5)
	.word _GetItem
	move.l G_APPLE(a5),-(sp)
	move.w #2,-(sp)
	pea G_R + R_ITEM2(a5)
	.word _GetItem

	| NewWindow(NIL, (0, 0, 342, 512), "", TRUE, plainDBox, -1, FALSE, 0), painted black: the menu is seen against it
	move.w #3,G_R + R_STAGE(a5)
	move.l #(WIN_TOP << 16) + WIN_LEFT,G_RECT(a5)
	move.l #((342 + WIN_TOP) << 16) + (512 + WIN_LEFT),G_RECT + 4(a5)
	clr.l -(sp)
	clr.l -(sp)
	pea G_RECT(a5)
	pea title_none(pc)
	move.b #1,-(sp)
	move.w #WIN_PROC,-(sp)
	move.l #-1,-(sp)
	clr.b -(sp)
	clr.l -(sp)
	.word _NewWindow
	move.l (sp)+,G_WIN(a5)
	beq 9f
	move.l G_WIN(a5),-(sp)
	.word _SetPort
	move.l G_WIN(a5),a0
	pea WP_PORTRECT(a0)
	.word _PaintRect
	move.w #SETTLE_PASSES,d6
	moveq #1,d5
	bsr pass_loop
	move.l G_WIN(a5),a0
	pea WP_PORTRECT(a0)
	.word _PaintRect
	move.w #4,G_R + R_STAGE(a5)
	lea name_m1(pc),a1
	bsr write_file

	| a mouse-down in the menu bar: MenuSelect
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
	clr.w -(sp)
	move.l G_EVENT + 10(a5),-(sp)
	pea G_RECT(a5)
	.word _FindWindow
	move.w (sp)+,d0
	cmp.w #IN_MENU_BAR,d0
	bne 2f
	addq.w #1,G_R + R_DOWNS(a5)
	clr.l -(sp)
	move.l G_EVENT + 10(a5),-(sp)
	.word _MenuSelect
	move.l (sp)+,G_R + R_SELECT(a5)
	bra 3f
2:	subq.w #1,d6
	bne 1b
3:	move.w #5,G_R + R_STAGE(a5)
	lea name_m2(pc),a1
	bsr write_file
9:	.word _ExitToShell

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

| Writes the record to the file named by a1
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
| the apple character of the system font, $14 (Inside Macintosh volume I, Menu Manager)
title_apple:	.byte 1, 0x14
	.even
items_apple:	.byte 22
	.ascii "About applemenu1...;(-"
	.even
title_file:	.byte 4
	.ascii "File"
	.even
items_file:	.byte 6
	.ascii "Quit/Q"
	.even
title_none:	.byte 0
	.even
name_m1:	.byte 8
	.ascii "APPLE.m1"
	.even
name_m2:	.byte 8
	.ascii "APPLE.m2"
