| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the menu definition fixture mdef1 (Inside Macintosh volume I and Macintosh Toolbox Essentials, Menu Manager, "Menu
| Records" and "Defining Your Own Menus"). The menuProc field of a menu's MenuInfo record is the handle of its menu definition procedure;
| the application's resource file has 'MDEF' 128 (mdef.s) and 'MENU' 129, which names it. Steps:
|   1. NewMenu(128, "T"), menuProc := GetResource('MDEF', 128), CalcMenuSize: the definition's size message sets the menu's size;
|   2. GetMenu(129): menuProc is the handle of 'MDEF' 128, and the definition sized the menu;
|   3. InsertMenu of the first menu, DrawMenuBar, and a document window "mdef1w" (top left (100, 100)), which carries the menu bar when
|      the menus are in the windows of the window system; the record goes to MDEF1.m1;
|      (with DISABLE_MENU defined, DisableItem(menu, 0) comes after InsertMenu: a disabled menu is pulled down all the same);
|   4. for HOLD_PASSES passes of 6 ticks or until one, a mouse-down in the menu bar and MenuSelect for it (the definition draws the menu
|      and finds the items); the record goes to MDEF1.m2.
	.include "mdef1.inc"
	.text
seg1_start:
	.word 0, 1

main:
	lea G_RECT(a5),a0
	move.w #BELOW_A5 / 4 - 2,d0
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
	pea title(pc)
	.word _NewMenu
	move.l (sp)+,G_M(a5)
	clr.l -(sp)
	move.l #MDEF_TYPE,-(sp)
	move.w #128,-(sp)
	.word _GetResource
	move.l (sp)+,G_MDEF(a5)
	beq done
	move.l G_M(a5),a0
	move.l (a0),a0
	move.l G_MDEF(a5),MI_PROC(a0)
	move.l G_M(a5),-(sp)
	.word _CalcMenuSize
	move.l G_M(a5),a0
	move.l (a0),a0
	move.w MI_WIDTH(a0),G_R + R_NEW_W(a5)
	move.w MI_HEIGHT(a0),G_R + R_NEW_H(a5)
	move.w G_R + R_SIZES(a5),G_R + R_NEW_SIZES(a5)

	move.w #2,G_R + R_STAGE(a5)
	clr.l -(sp)
	move.w #129,-(sp)
	.word _GetRMenu
	move.l (sp)+,G_M2(a5)
	beq done
	move.l G_M2(a5),a0
	move.l (a0),a0
	move.l MI_PROC(a0),d0
	cmp.l G_MDEF(a5),d0
	bne 2f
	move.w #1,G_R + R_GET_PROC(a5)
2:	move.w MI_WIDTH(a0),G_R + R_GET_W(a5)
	move.w MI_HEIGHT(a0),G_R + R_GET_H(a5)

	move.w #3,G_R + R_STAGE(a5)
	move.l G_M(a5),-(sp)
	clr.w -(sp)
	.word _InsertMenu
	.ifdef DISABLE_MENU
	move.l G_M(a5),-(sp)		| the whole menu is disabled (item 0): its title is dimmed, and it can still be pulled down
	clr.w -(sp)
	.word _DisableItem
	.endif
	.word _DrawMenuBar
	move.l #0x00640064,G_RECT(a5)
	move.l #0x00C8012C,G_RECT + 4(a5)
	clr.l -(sp)
	clr.l -(sp)
	pea G_RECT(a5)
	pea title_window(pc)
	move.b #1,-(sp)
	clr.w -(sp)
	move.l #-1,-(sp)
	clr.b -(sp)
	clr.l -(sp)
	.word _NewWindow
	addq.l #4,sp
	move.w #SETTLE_PASSES,d6
	moveq #1,d5
	bsr pass_loop
	lea name_m1(pc),a1
	bsr write_file

	| a mouse-down in the menu bar, then MenuSelect
	move.w #4,G_R + R_STAGE(a5)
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
9:	move.w #5,G_R + R_STAGE(a5)
done:
	lea name_m2(pc),a1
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
title:	.byte 1
	.ascii "T"
	.even
title_window:	.byte 6
	.ascii "mdef1w"
	.even
name_m1:	.byte 8
	.ascii "MDEF1.m1"
	.even
name_m2:	.byte 8
	.ascii "MDEF1.m2"
	.even
