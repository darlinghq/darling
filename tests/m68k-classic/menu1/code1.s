| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the MenuInfo fixture. Makes a menu (NewMenu, AppendMenu, InsertMenu) and reads and writes its MenuInfo record
| through the MenuHandle (menuID, enableFlags, the title in menuData) while it calls the Menu Manager (DisableItem, EnableItem,
| CheckItem, SetItem, GetItem, SetItemIcon, GetItemIcon, CountMItems, GetMHandle, SetMenuFlash); the record must follow the menu
| and the menu the record. Writes the result record to the file "MENU1.result" and calls _ExitToShell.
	.include "menu1.inc"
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

	| mh = NewMenu(128, "Test"); AppendMenu(mh, "One;Two;Three"); InsertMenu(mh, 0)
	clr.l -(sp)
	move.w #128,-(sp)
	pea title(pc)
	.word _NewMenu
	move.l (sp)+,G_MENU(a5)
	beq done
	move.l G_MENU(a5),-(sp)
	pea items(pc)
	.word _AppendMenu
	move.l G_MENU(a5),-(sp)
	clr.w -(sp)
	.word _InsertMenu

	| the record through the handle
	move.l G_MENU(a5),a0
	move.l (a0),a0
	move.w (a0),G_RECORD + R_ID(a5)
	move.l 10(a0),G_RECORD + R_FLAGS0(a5)
	lea 14(a0),a1			| menuData: the title as a Pascal string
	lea title(pc),a2
	moveq #0,d0
	move.b (a1),d0
	cmp.b (a2),d0
	bne 3f
2:	cmp.b (a1)+,(a2)+
	bne 3f
	dbra d0,2b
	move.w #1,G_RECORD + R_TITLE_OK(a5)
3:
	move.l G_MENU(a5),-(sp)
	.word _CalcMenuSize
	subq.l #2,sp
	move.l G_MENU(a5),-(sp)
	.word _CountMItems
	move.w (sp)+,G_RECORD + R_COUNT(a5)

	| DisableItem(mh, 2)
	move.l G_MENU(a5),-(sp)
	move.w #2,-(sp)
	.word _DisableItem
	move.l G_MENU(a5),a0
	move.l (a0),a0
	move.l 10(a0),G_RECORD + R_FLAGS_DIS2(a5)

	| the program clears the bit of item 3 in enableFlags itself (the low byte of the long: bit 3), then makes a Menu Manager call
	bclr #3,13(a0)
	move.l G_MENU(a5),-(sp)
	move.w #1,-(sp)
	move.w #0x0100,-(sp)		| CheckItem(mh, 1, TRUE)
	.word _CheckItem
	move.l G_MENU(a5),a0
	move.l (a0),a0
	move.l 10(a0),G_RECORD + R_FLAGS_CLR3(a5)

	| EnableItem(mh, 2)
	move.l G_MENU(a5),-(sp)
	move.w #2,-(sp)
	.word _EnableItem
	move.l G_MENU(a5),a0
	move.l (a0),a0
	move.l 10(a0),G_RECORD + R_FLAGS_EN2(a5)

	| the mark of item 1 (the check mark, 0x12)
	move.l G_MENU(a5),-(sp)
	move.w #1,-(sp)
	move.w #0x5555,G_BUF(a5)
	pea G_BUF(a5)
	.word _GetItemMark
	move.w G_BUF(a5),G_RECORD + R_MARK(a5)	| a VAR CHAR is a word with the character in its low byte

	| the style of item 1 (plain): a VAR Style is a word as well
	move.l G_MENU(a5),-(sp)
	move.w #1,-(sp)
	move.w #0x5555,G_BUF(a5)
	pea G_BUF(a5)
	.word _GetItemStyle
	move.w G_BUF(a5),G_RECORD + R_STYLE(a5)

	| SetItem(mh, 2, "NewTwo"); GetItem(mh, 2, buffer)
	move.l G_MENU(a5),-(sp)
	move.w #2,-(sp)
	pea newtwo(pc)
	.word _SetItem
	move.l G_MENU(a5),-(sp)
	move.w #2,-(sp)
	pea G_BUF(a5)
	.word _GetItem
	lea G_BUF(a5),a1
	lea newtwo(pc),a2
	moveq #0,d0
	move.b (a1),d0
	cmp.b (a2),d0
	bne 5f
4:	cmp.b (a1)+,(a2)+
	bne 5f
	dbra d0,4b
	move.w #1,G_RECORD + R_TEXT_OK(a5)
5:
	| SetItemIcon(mh, 1, 5); GetItemIcon(mh, 1, @icon)
	move.l G_MENU(a5),-(sp)
	move.w #1,-(sp)
	move.w #5,-(sp)
	.word _SetItemIcon
	move.l G_MENU(a5),-(sp)
	move.w #1,-(sp)
	pea G_BUF(a5)
	.word _GetItemIcon
	move.w G_BUF(a5),G_RECORD + R_ICON(a5)

	| GetMHandle(128) is the handle
	subq.l #4,sp
	move.w #128,-(sp)
	.word _GetMHandle
	move.l (sp)+,d0
	cmp.l G_MENU(a5),d0
	bne 6f
	move.w #1,G_RECORD + R_HANDLE_EQ(a5)
6:
	| the program gives the menu another ID through the record; GetMHandle(129) then finds it
	move.l G_MENU(a5),a0
	move.l (a0),a0
	move.w #129,(a0)
	move.l G_MENU(a5),-(sp)
	.word _CalcMenuSize
	subq.l #4,sp
	move.w #129,-(sp)
	.word _GetMHandle
	move.l (sp)+,d0
	cmp.l G_MENU(a5),d0
	bne 7f
	move.w #1,G_RECORD + R_ID2_EQ(a5)
7:
	move.w #3,-(sp)
	.word _SetMenuFlash
	move.w LM_MenuFlash,G_RECORD + R_FLASH(a5)

	| the flags of a handle (Memory Manager): HPurge sets the purgeable bit, HLock the lock bit, HGetState reports both
	moveq #16,d0
	.word _NewHandle
	move.l a0,a2
	move.l a2,a0
	.word _HPurge
	move.l a2,a0
	.word _HLock
	move.l a2,a0
	.word _HGetState
	and.w #0xFF,d0
	move.w d0,G_RECORD + R_HSTATE(a5)

	| menuData lists the items after the title: AppendMenu adds one with a keyboard equivalent, then the bytes are compared
	move.l G_MENU(a5),-(sp)
	pea fourth(pc)
	.word _AppendMenu
	move.l G_MENU(a5),a0
	move.l (a0),a0
	lea 19(a0),a1			| after the title "Test"
	lea itemdata(pc),a2
	moveq #itemdata_end - itemdata - 1,d0
8:	cmp.b (a1)+,(a2)+
	bne done
	dbra d0,8b
	move.w #1,G_RECORD + R_ITEMS_OK(a5)
done:
	| the keyboard equivalent of item 4: a VAR CHAR
	move.l G_MENU(a5),-(sp)
	move.w #4,-(sp)
	move.w #0x5555,G_BUF(a5)
	pea G_BUF(a5)
	.word _GetItemCmd
	move.w G_BUF(a5),G_RECORD + R_CMD(a5)

	bsr write_result
	.word _ExitToShell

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
title:		.byte 4
	.ascii "Test"
items:		.byte 13
	.ascii "One;Two;Three"
newtwo:		.byte 6
	.ascii "NewTwo"
fourth:		.byte 6
	.ascii "Four/K"
| each item: its text, then the icon number, the keyboard equivalent, the marking character and the style; a zero byte ends the list
itemdata:	.byte 3
	.ascii "One"
	.byte 5, 0, 0x12, 0
	.byte 6
	.ascii "NewTwo"
	.byte 0, 0, 0, 0
	.byte 5
	.ascii "Three"
	.byte 0, 0, 0, 0
	.byte 4
	.ascii "Four"
	.byte 0, 'K', 0, 0
	.byte 0
itemdata_end:
result_name:	.byte 12
	.ascii "MENU1.result"
