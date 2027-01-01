| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the standard menu definition fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of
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

	.set _NewWindow, 0xA913
	.set _SetPort, 0xA873
	.set _EraseRect, 0xA8A3
	.set _GetPixel, 0xA865
	.set _DisposeHandle, 0xA023
	.set _GetResource, 0xA9A0
	.set _GetRMenu, 0xA9BF
	.set _DeleteMenu, 0xA936
	.set RES_MDEF, 0x4D444546

	.set G_QD_THEPORT, -4
	.set G_RECORD, -240		| the result record, RECORD_SIZE bytes
	.set G_PB, -368			| an HFS parameter block, 128 bytes
	.set G_NEW, -372		| long: a menu made with NewMenu
	.set G_GET, -376		| long: a menu made with GetMenu
	.set G_GONE, -380		| long: a menu that is disposed of with DisposeHandle
	.set G_BLOCK, -384		| long: the handle made after it
	.set G_RECT, -392		| a Rect
	.set G_ITEM, -394		| word
	.set G_WINDOW, -398		| long: the window the standard definition draws into
	.set G_BOUNDS, -406		| a Rect, the window's
	.set G_OWN, -410		| long: the handle of a definition of our own
	.set G_STD, -414		| long: menuProc of the standard definition
	.set G_SIZE, -418		| long: menuWidth and menuHeight as the standard definition gives them
	.set G_CALLS, -420		| word: how often the definition that passes on was called
	.set BELOW_A5, 424
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH
	.set BLOCK_SIZE, 270		| the size of a menu record with a Str255 title

| The result record, written big-endian to the file MDFS1.result: words.
	.set R_MAGIC, 0			| 'MDF1'
	.set R_NEW, 4			| 1: menuProc of a menu made with NewMenu is not NIL
	.set R_GET, 6			| 1: menuProc of a menu made with GetMenu (resource with definition ID 0) is not NIL
	.set R_SAME, 8			| 1: the two are the same handle
	.set R_RES, 10			| 1: it is the handle GetResource('MDEF', 0) gives
	.set R_STACK, 12		| 1: the procedure behind the handle returns and pops its parameters
	.set R_ITEMS, 14		| the number of items of the GetMenu menu afterwards
	.set R_BLOCK, 16		| 1: a handle made after DisposeHandle of a menu keeps its bytes through later menu calls
	.set R_DRAW, 20			| 1: the draw message left ink in the first row
	.set R_CHOOSE, 22		| the item the choose message gives for a point in the first row
	.set R_OUTSIDE, 24		| and for a point below the menu, after that
	.set R_DISABLED, 26		| and for the first row once the item is disabled
	.set R_GONE, 28			| 1: a definition that disposes of another menu returns and the menu it sizes keeps its item
	.set R_CALLS, 18		| the number of calls of a definition that passes on, for one CalcMenuSize
	.set R_PASS, 30			| 1: it gets the standard size from the standard definition and may change it
	.set RECORD_SIZE, 32
	.set RECORD_MAGIC, 0x4D444631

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
