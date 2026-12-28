| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the MenuInfo fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of
| tools/classic-gen (Multiversal, MIT); frames follow Inside Macintosh volume I "Using Assembly Language" (I-90, I-91).
	.set _LoadSeg, 0xA9F0
	.set _NewHandle, 0xA122
	.set _HLock, 0xA029
	.set _HPurge, 0xA049
	.set _HGetState, 0xA069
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
	.set _DisposeMenu, 0xA932
	.set _AppendMenu, 0xA933
	.set _InsertMenu, 0xA935
	.set _EnableItem, 0xA939
	.set _DisableItem, 0xA93A
	.set _SetItemIcon, 0xA940
	.set _GetItemIcon, 0xA93F
	.set _CheckItem, 0xA945
	.set _GetItem, 0xA946
	.set _SetItem, 0xA947
	.set _GetItemMark, 0xA943
	.set _GetItemStyle, 0xA941
	.set _GetItemCmd, 0xA84E
	.set _GetMHandle, 0xA949
	.set _CountMItems, 0xA950
	.set _CalcMenuSize, 0xA948
	.set _SetMenuFlash, 0xA94A

	.set LM_MenuFlash, 0xA24

	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

	.set G_QD_THEPORT, -4
	.set G_RECORD, -176		| the result record, RECORD_SIZE bytes
	.set G_PB, -320			| an HFS parameter block, 128 bytes
	.set G_MENU, -324		| long: the MenuHandle
	.set G_BUF, -584		| a Str255
	.set BELOW_A5, 584
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The result record, written big-endian to the file MENU1.result.
	.set R_MAGIC, 0			| 'MEN1'
	.set R_ID, 4			| word: menuID read through the handle
	.set R_COUNT, 6			| word: CountMItems
	.set R_FLAGS0, 8		| long: enableFlags after NewMenu, AppendMenu of three items, InsertMenu
	.set R_FLAGS_DIS2, 12		| long: after DisableItem(menu, 2)
	.set R_FLAGS_CLR3, 16		| long: after the program cleared bit 3 itself and made another menu call
	.set R_FLAGS_EN2, 20		| long: after EnableItem(menu, 2)
	.set R_MARK, 24			| word: GetItemMark after CheckItem(menu, 1, TRUE)
	.set R_TEXT_OK, 26		| word: 1 when GetItem(menu, 2) is "NewTwo" after SetItem
	.set R_ICON, 28			| word: GetItemIcon after SetItemIcon(menu, 1, 5)
	.set R_HANDLE_EQ, 30		| word: 1 when GetMHandle(128) is the handle NewMenu returned
	.set R_ID2_EQ, 32		| word: 1 when, after the program set menuID to 129, GetMHandle(129) is the handle
	.set R_TITLE_OK, 34		| word: 1 when menuData is "Test"
	.set R_FLASH, 36		| word: MenuFlash after SetMenuFlash(3)
	.set R_HSTATE, 38		| word: HGetState of a new handle after HPurge and HLock (the purgeable bit 0x40 and the lock bit 0x80)
	.set R_ITEMS_OK, 40		| word: 1 when the items of menuData are those of the menu
	.set R_STYLE, 42		| word: GetItemStyle of the plain item 1
	.set R_CMD, 44		| word: GetItemCmd of item 4 (Four/K)
	.set RECORD_SIZE, 48
	.set RECORD_MAGIC, 0x4D454E31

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
