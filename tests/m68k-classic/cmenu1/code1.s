| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the menu choice fixture cmenu1, a 24-bit application of the classic screen. It makes the menu File with 30 items (more
| than fit under the title on a 342-point screen, so the Menu Manager moves the menu up and it covers part of the menu bar), draws
| the menu bar, writes the record to CMN1.m1, then waits up to HOLD_PASSES passes of 6 ticks for a mouse-down in the menu bar, calls
| MenuSelect for it and writes the result to CMN1.m2 (run.sh drives the mouse). Macintosh Toolbox Essentials, Menu Manager: MenuSelect
| tracks the mouse while the button is down or, after a click on a title, until the next click, and returns the menu ID in the high
| word and the item in the low word of its result, or 0 when no item was chosen.
	.include "cmenu1.inc"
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
	.word _DrawMenuBar
	move.w #2,G_R + R_STAGE(a5)
	lea name_m1(pc),a1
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
3:	move.w #3,G_R + R_STAGE(a5)
	lea name_m2(pc),a1
	bsr write_file
	.word _ExitToShell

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
title_file:	.byte 4
	.ascii "File"
	.even
items_file:	.byte 89
	.ascii "A1;A2;A3;A4;A5;A6;A7;A8;A9;B1;B2;B3;B4;B5;B6;B7;B8;B9;C1;C2;C3;C4;C5;C6;C7;C8;C9;D1;D2;D3"
	.even
name_m1:	.byte 7
	.ascii "CMN1.m1"
	.even
name_m2:	.byte 7
	.ascii "CMN1.m2"
