| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the system font fixture sysfont1, a 24-bit application on the classic screen. It makes the menus File (ID 128) and
| Edit (ID 129), draws the menu bar (Inside Macintosh volume I, Menu Manager), and records MBarHeight and the low-memory global
| SysFontFam; then, in a hidden window, the system font as QuickDraw has it (Inside Macintosh: Text, Font Manager): GetFontName(0),
| GetFNum of that name, and TextFont(0) and TextSize(12)'s GetFontInfo and StringWidth("File"). It writes the record and the screen's
| pixels to SYSF1.m1 and quits.
	.include "sysfont1.inc"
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

main:
	lea G_NAME(a5),a0
	move.w #(G_R + R_SIZE - G_NAME) / 4 - 1,d0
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
	move.w LM_SysFontFam,G_R + R_SYSFAM(a5)

	| the family name of the system font, and the number of that name
	move.w #2,G_R + R_STAGE(a5)
	clr.w -(sp)
	pea G_NAME(a5)
	.word _GetFName
	pea G_NAME(a5)
	pea G_R + R_FNUM(a5)
	.word _GetFNum
	lea G_NAME(a5),a0
	lea G_R + R_NAME(a5),a1
	moveq #31,d0
1:	move.b (a0)+,(a1)+
	dbra d0,1b

	| NewWindow(NIL, rect, "", FALSE, documentProc, -1, FALSE, 0), SetPort(it): a port with the font fields
	move.w #3,G_R + R_STAGE(a5)
	clr.l -(sp)
	clr.l -(sp)
	pea window_rect(pc)
	pea empty_title(pc)
	clr.w -(sp)
	clr.w -(sp)
	move.l #-1,-(sp)
	clr.w -(sp)
	clr.l -(sp)
	.word _NewWindow
	move.l (sp),G_WIN(a5)
	.word _SetPort
	clr.w -(sp)
	.word _TextFont
	move.w #12,-(sp)
	.word _TextSize
	pea G_R + R_INFO(a5)
	.word _GetFontInfo
	clr.w -(sp)
	pea title_file(pc)
	.word _StringWidth
	move.w (sp)+,G_R + R_WIDTH(a5)

	move.w #SETTLE_PASSES,d6
	moveq #1,d5
	bsr pass_loop
	lea G_QD_SCREENBITS(a5),a0
	lea G_R + R_SB(a5),a1
	moveq #13,d0
1:	move.b (a0)+,(a1)+
	dbra d0,1b
	move.w #4,G_R + R_STAGE(a5)
	lea name_m1(pc),a1
	bsr write_file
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
window_rect:	.word 100, 100, 150, 300	| top, left, bottom, right
empty_title:	.byte 0
	.even
title_file:	.byte 4
	.ascii "File"
	.even
items_file:	.byte 10
	.ascii "Open;Close"
	.even
title_edit:	.byte 4
	.ascii "Edit"
	.even
items_edit:	.byte 4
	.ascii "Undo"
	.even
name_m1:	.byte 8
	.ascii "SYSF1.m1"
