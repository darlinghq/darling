| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the classic screen fixture cscreen4, a 24-bit application. It makes the menu File, draws the menu bar once, then makes a
| plainDBox window as large as the screen (0, 0, 342, 512: over the menu bar's place and the screen's corners), paints all of its port
| black and erases a square at its bottom left. Then it writes the record and the screen's pixels to CSCR4.m1. The desktop of the
| Window Manager, where windows are shown, is the gray region, the screen less the menu bar (Macintosh Toolbox Essentials, Window
| Manager): the menu bar and the screen's corners stay. With HOLD_PASSES, it then paints the window again and, for HOLD_PASSES passes
| of 6 ticks or until one, waits for a mouse-down in the menu bar and calls MenuSelect for it: the menu is pulled down over the
| window (run.sh looks at it on the host's display while the mouse is held). Then CSCR4.m2.
	.include "cscreen4.inc"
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

	move.w #1,G_R + R_STAGE(a5)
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
	| the submenu 100 of the item Sub (Macintosh Toolbox Essentials, Menu Manager: InsertMenu(menu, -1))
	clr.l -(sp)
	move.w #100,-(sp)
	pea title_file(pc)
	.word _NewMenu
	move.l (sp),a2
	move.l a2,-(sp)
	pea items_sub(pc)
	.word _AppendMenu
	move.w #-1,-(sp)
	.word _InsertMenu
	.word _DrawMenuBar

	| NewWindow(NIL, (0, 0, 342, 512), "", TRUE, plainDBox, -1, FALSE, 0)
	move.w #2,G_R + R_STAGE(a5)
	move.l #0x00000000,G_RECT(a5)
	move.l #0x01560200,G_RECT + 4(a5)
	clr.l -(sp)
	clr.l -(sp)
	pea G_RECT(a5)
	pea title_none(pc)
	move.b #1,-(sp)
	move.w #PLAIN_DBOX,-(sp)
	move.l #-1,-(sp)
	clr.b -(sp)
	clr.l -(sp)
	.word _NewWindow
	move.l (sp)+,G_WIN(a5)
	tst.l G_WIN(a5)
	beq 9f
	move.w #3,G_R + R_STAGE(a5)
	move.l G_WIN(a5),-(sp)
	.word _SetPort
	move.l G_WIN(a5),a0
	pea WP_PORTRECT(a0)
	.word _PaintRect
	move.l #0x013A0000,G_RECT(a5)		| (314, 0, 342, 28)
	move.l #0x0156001C,G_RECT + 4(a5)
	pea G_RECT(a5)
	.word _EraseRect
	move.w #SETTLE_PASSES,d6
	moveq #1,d5
	bsr pass_loop
	| painted again after the events, as a program does in its update
	move.l G_WIN(a5),a0
	pea WP_PORTRECT(a0)
	.word _PaintRect
	pea G_RECT(a5)
	.word _EraseRect
	move.w #SETTLE_PASSES,d6
	moveq #1,d5
	bsr pass_loop
	move.w #4,G_R + R_STAGE(a5)
9:	lea G_QD_SCREENBITS(a5),a0
	lea G_R + R_SB(a5),a1
	moveq #13,d0
1:	move.b (a0)+,(a1)+
	dbra d0,1b
	lea name_m1(pc),a1
	bsr write_file

	move.w #HOLD_PASSES,d6
	beq 9f
	tst.l G_WIN(a5)
	beq 9f
	move.l G_WIN(a5),a0
	pea WP_PORTRECT(a0)
	.word _PaintRect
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
items_file:	.byte 30
	.ascii "Open;Close;Save;Quit/Q;Sub/\033!d"
	.even
items_sub:	.byte 3
	.ascii "One"
	.even
title_none:	.byte 0
	.even
name_m1:	.byte 8
	.ascii "CSCR4.m1"
	.even
name_m2:	.byte 8
	.ascii "CSCR4.m2"
