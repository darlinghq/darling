| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2027 Lubos Dolezel
| Constants of the fontlist1 fixture (our own source, GNU as syntax for m68k-elf). Trap words are those of Inside Macintosh.
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _InitGraf, 0xA86E
	.set _InitFonts, 0xA8FE
	.set _InitWindows, 0xA912
	.set _InitMenus, 0xA930
	.set _GetResource, 0xA9A0
	.set _NewMenu, 0xA931
	.set _AddResMenu, 0xA94D
	.set _CountMItems, 0xA950
	.set _GetItem, 0xA946
	.set _GetFNum, 0xA900
	.set _GetFName, 0xA8FF
	.set _BlockMove, 0xA02E
	.set _NewPtrClear, 0xA31E
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _Write, 0xA003
	.set _Close, 0xA001

	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH
	.set BELOW_A5, 1200

	.set G_QD_THEPORT, -4			| the last of the QuickDraw globals, which lie below it (206 bytes)
	.set G_NUMBER, -210
	.set G_ASKED, -480			| a Str255
	.set G_NAME, -740			| a Str255
	.set G_PB, -900
	.set PB_SIZE, 128

| The result, big-endian, in the file FONTLIST1.result: a header, then an entry for each item of the font menu.
	.set H_MAGIC, 0				| 'FLS1'
	.set H_COUNT, 4				| word: CountMItems of the menu
	.set H_NUMBER, 6			| word: GetFNum of the name in 'STR ' 128
	.set H_NAME, 8				| Str63: GetFontName of that number
	.set HEADER_SIZE, 72
	.set E_NUMBER, 0			| word: GetFNum of the item's text
	.set E_NAME, 2				| Str63: the item's text
	.set ENTRY_SIZE, 66
	.set NAME_MAX, 63
	.set RESULT_MAGIC, 0x464c5331

	.set IO_NAMEPTR, 18
	.set IO_PERMSSN, 27
	.set IO_BUFFER, 32
	.set IO_REQCOUNT, 36
	.set IO_POSMODE, 44
	.set IO_POSOFFSET, 46
	.set FS_WR_PERM, 2
	.set FS_FROM_START, 1
	.set DUP_FN_ERR, -48
