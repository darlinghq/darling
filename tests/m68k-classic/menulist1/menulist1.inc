| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the MenuList fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of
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
	.set G_FILE, -324		| long: the MenuHandle of the File menu
	.set G_EDIT, -328		| long: the MenuHandle of the Edit menu
	.set G_SUB, -332		| long: the MenuHandle of the submenu
	.set G_BUF, -592		| a Str255
	.set BELOW_A5, 592
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

	.set _DeleteMenu, 0xA936
	.set LM_MenuList, 0xA1C

| The result record, written big-endian to the file MLST1.result: words. Offsets of the menu list from Inside Macintosh:
| Macintosh Toolbox Essentials, Menu Manager, "The Menu List".
	.set R_MAGIC, 0			| 'MLS1'
	.set R_INIT, 4			| 1: MenuList is a handle after InitMenus, with lastMenu 0
	.set R_LAST, 6			| lastMenu after File and Edit are in the menu bar and a submenu is inserted
	.set R_FIRST, 8			| 1: the record at offset 6 is the File menu
	.set R_SECOND, 10		| 1: the record at offset 12 is the Edit menu
	.set R_LEFTS, 12		| 1: menuLeft of Edit is greater than that of File, and lastRight greater than that
	.set R_HLAST, 14		| lastHMenu
	.set R_HMENU, 16		| 1: the submenu record holds the submenu
	.set R_LAST_DEL, 18		| lastMenu after DeleteMenu of File
	.set R_FIRST_DEL, 20		| 1: the record at offset 6 is then the Edit menu
	.set R_TITLE, 22		| 1: the title of the first menu of the list, read through its handle, is "Edit"
	.set RECORD_SIZE, 24
	.set RECORD_MAGIC, 0x4D4C5331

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
