| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the menu definition fixture mdef1 (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of
| tools/classic-gen (Multiversal, MIT); frames follow Inside Macintosh volume I "Using Assembly Language" (I-90, I-91).
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _Write, 0xA003
	.set _Close, 0xA001
	.set _InitGraf, 0xA86E
	.set _InitFonts, 0xA8FE
	.set _InitWindows, 0xA912
	.set _InitMenus, 0xA930
	.set _TEInit, 0xA9CC
	.set _InitDialogs, 0xA97B
	.set _NewMenu, 0xA931
	.set _GetRMenu, 0xA9BF
	.set _DisableItem, 0xA93A
	.set _InsertMenu, 0xA935
	.set _DrawMenuBar, 0xA937
	.set _CalcMenuSize, 0xA948
	.set _MenuSelect, 0xA93D
	.set _FindWindow, 0xA92C
	.set _WaitNextEvent, 0xA860
	.set _GetResource, 0xA9A0
	.set _PaintRect, 0xA8A2
	.set _InvertRect, 0xA8A4
	.set _GetPixel, 0xA865
	.set _NewWindow, 0xA913

	.ifndef HOLD_PASSES
	.set HOLD_PASSES, 0
	.endif
	.set SETTLE_PASSES, 30		| event-loop passes of 1 tick after the menu bar is drawn

| The jump table: one routine in segment 1.
	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

| The menu definition function's messages (Inside Macintosh volume I, Menu Manager, "Defining Your Own Menus") and its menu: three
| items of 16 pixels, 64 pixels wide
	.set MSG_DRAW, 0
	.set MSG_CHOOSE, 1
	.set MSG_SIZE, 2
	.set ITEM_HEIGHT, 16
	.set MENU_W, 64
	.set MENU_H, 48
| MenuInfo (Macintosh Toolbox Essentials, Menu Manager, "Menu Records")
	.set MI_WIDTH, 2
	.set MI_HEIGHT, 4
	.set MI_PROC, 6

| The A5 world. The QuickDraw globals end with thePort at -4(A5) (Imaging With QuickDraw, Table 2-1).
	.set G_QD_THEPORT, -4
	.set G_R, -240			| the record, R_SIZE bytes
	.set G_PB, -368			| an HFS parameter block, 128 bytes
	.set G_EVENT, -384		| an EventRecord, 16 bytes
	.set G_WIN, -388		| a WindowPtr (FindWindow's VAR)
	.set G_M, -392			| the menu of NewMenu
	.set G_M2, -396			| the menu of GetMenu
	.set G_MDEF, -400		| the handle of 'MDEF' 128
	.set G_RECT, -408		| a Rect
	.set BELOW_A5, 408
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The record, written to MDEF1.m1 (the menu bar is drawn) and MDEF1.m2 (after MenuSelect). The definition function (mdef.s) writes its
| fields in the application's A5 world, which is the A5 it is called with.
	.set R_MAGIC, 0			| 'MDF1'
	.set R_STAGE, 4			| word: the number of the last step reached
	.set R_NEW_W, 6			| NewMenu, menuProc := the MDEF's handle, CalcMenuSize: menuWidth
	.set R_NEW_H, 8			| ... menuHeight
	.set R_NEW_SIZES, 10		| ... the size messages the definition got
	.set R_GET_PROC, 12		| GetMenu(129), whose 'MENU' names 'MDEF' 128: menuProc is the MDEF's handle (1)
	.set R_GET_W, 14		| ... menuWidth
	.set R_GET_H, 16		| ... menuHeight
	.set R_SIZES, 18		| word: size messages in all
	.set R_DRAWS, 20		| word: draw messages
	.set R_CHOOSES, 22		| word: choose messages
	.set R_DRAW_RECT, 24		| the menuRect of the last draw message (8 bytes)
	.set R_PORT_OK, 32		| at the draw message thePort is set and its portRect holds menuRect (1)
	.set R_PIX1, 34			| GetPixel in the first item after the definition painted it (1: black)
	.set R_PIX2, 36			| GetPixel in the second item, which the Menu Manager erased (0: white)
	.set R_CHOOSE_MAX, 38		| the highest item a choose message found
	.set R_SELECT, 40		| long: MenuSelect's result
	.set R_DOWNS, 44		| word: the mouse-downs in the menu bar
	.set R_SIZE, 46

	.set RECORD_MAGIC, 0x4D444631
	.set MDEF_TYPE, 0x4D444546
	.set MOUSE_DOWN, 1
	.set IN_MENU_BAR, 1

	.set PB_SIZE, 128
	.set IO_NAMEPTR, 18
	.set IO_PERMSSN, 27
	.set IO_BUFFER, 32
	.set IO_REQCOUNT, 36
	.set IO_POSMODE, 44
	.set IO_POSOFFSET, 46
	.set FS_WR_PERM, 2
	.set FS_FROM_START, 1
	.set DUP_FN_ERR, -48
