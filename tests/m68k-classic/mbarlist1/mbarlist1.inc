| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the menu bar list fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of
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
	.set _ClearMenuBar, 0xA934
	.set _DrawMenuBar, 0xA937
	.set _GetMenuBar, 0xA93B
	.set _SetMenuBar, 0xA93C
	.set _AddResMenu, 0xA94D
	.set _GetNewMBar, 0xA9C0

	.set LM_MenuList, 0xA1C

	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

	.set G_QD_THEPORT, -4
	.set G_RECORD, -176		| the result record, RECORD_SIZE bytes
	.set G_PB, -320			| an HFS parameter block, 128 bytes
	.set G_LIST, -324		| long: the handle of GetNewMBar
	.set G_FIRST, -328		| long: the MenuHandle of its first record
	.set G_COPY, -332		| long: the handle of GetMenuBar
	.set BELOW_A5, 336
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The result record, written big-endian to the file MBL1.result: words. Offsets of the menu list from Inside Macintosh:
| Macintosh Toolbox Essentials, Menu Manager, "The Menu List".
	.set R_MAGIC, 0			| 'MBL1'
	.set R_LAST, 4			| lastMenu of the list of GetNewMBar(128)
	.set R_FIRST_ID, 6		| menuID of the MenuInfo record of the record at offset 6
	.set R_SECOND_ID, 8		| menuID of the record at offset 12
	.set R_NOT_YET, 10		| 1: lastMenu of MenuList is still 0 after GetNewMBar
	.set R_SET, 12			| 1: after SetMenuBar, MenuList has lastMenu 12 and the same first MenuHandle
	.set R_ADDRES, 14		| 1: AddResMenu of the first record's menu returned
	.set R_GET, 16			| 1: GetMenuBar is another handle with lastMenu 12 and the same first MenuHandle
	.set R_CLEARED, 18		| lastMenu of MenuList after ClearMenuBar
	.set R_RESET, 20		| 1: SetMenuBar of the GetMenuBar copy has lastMenu 12 and menu 129 second
	.set RECORD_SIZE, 24
	.set RECORD_MAGIC, 0x4D424C31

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
