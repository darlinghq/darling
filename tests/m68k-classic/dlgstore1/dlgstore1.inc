| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the dialog storage fixture dlgstore1 (our own source, GNU as syntax for m68k-elf). Frames follow Inside Macintosh volume I
| "Using Assembly Language" (I-90, I-91).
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
	.set _GetNewDialog, 0xA97C
	.set _FrontWindow, 0xA924
	.set _GetWRefCon, 0xA917
	.set _SetDItem, 0xA98E
	.set _DrawDialog, 0xA981
	.set _CloseDialog, 0xA982

	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

| The A5 world
	.set G_QD_THEPORT, -4
	.set G_R, -240			| the record, R_SIZE bytes
	.set G_PB, -368			| an HFS parameter block, 128 bytes
	.set G_RECT, -376		| a Rect
	.set G_STORAGE, -546		| the storage of a dialog record (170 bytes)
	.set BELOW_A5, 548
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

	.set WINDOW_KIND, 108		| fields of the DialogRecord
	.set REF_CON, 152
	.set TEXT_H, 160
	.set DEF_ITEM, 168
	.set WINDOW_LIST, 0x9D6		| the low-memory global WindowList

| The record, written to DSTO.r1 (see code1.s)
	.set R_MAGIC, 0			| 'DST1'
	.set R_STAGE, 4			| word
	.set R_KIND, 6			| word: windowKind in the storage
	.set R_STORAGE, 8		| the address of the storage
	.set R_DIALOG, 12		| what GetNewDialog gave
	.set R_REFCON, 16		| refCon in the storage
	.set R_TEXTH, 20		| textH in the storage
	.set R_FRONT, 24		| FrontWindow
	.set R_LIST, 28			| WindowList
	.set R_WRITTEN, 32		| GetWRefCon after the application wrote refCon in the storage
	.set R_ITEM, 36			| the dialog that the user item procedure got
	.set R_AFTER, 40		| refCon in the storage after CloseDialog
	.set R_CLOSED, 44		| FrontWindow after CloseDialog
	.set R_DEFITEM, 48		| word: aDefItem in the storage
	.set R_SIZE, 50

	.set RECORD_MAGIC, 0x44535431
	.set REFCON, 0x0BADCAFE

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
