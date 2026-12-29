| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the dlgsel1 fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of tools/classic-gen (Multiversal, MIT).
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _NewDialog, 0xA97D
	.set _DisposDialog, 0xA983
	.set _DrawDialog, 0xA981
	.set _GetDialogItem, 0xA98D
	.set _SetDialogItem, 0xA98E
	.set _PtrToHand, 0xA9E3
	.set _DialogSelect, 0xA980
	.set _SelIText, 0xA97E
	.set _GetIText, 0xA990
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _Write, 0xA003
	.set _Close, 0xA001

	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH
	.set BELOW_A5, 576

	.set G_RECORD, -64
	.set G_RECT, -72
	.set G_HIT, -74			| word: the item DialogSelect named
	.set G_BOX, -88
	.set G_ITEMH, -92		| long: the handle GetDialogItem gave
	.set G_TYPE, -94
	.set G_DIALOG, -98		| long: the dialog DialogSelect named
	.set G_PB, -260
	.set G_EVENT, -280		| an EventRecord
	.set G_STRING, -540		| a Str255

	.set PB_SIZE, 128
| The result record, big-endian, in the file DLGSEL1.result.
	.set R_MAGIC, 0			| 'DSL1'
	.set R_HIT, 4			| word: the item DialogSelect named for the first key
	.set R_FIRST, 6			| 8 bytes: the text after the first key, a Pascal string
	.set R_SELECTED, 14		| 8 bytes: the text after SelIText and another key
	.set RECORD_SIZE, 22
	.set RECORD_MAGIC, 0x44534C31

	.set IO_NAMEPTR, 18
	.set IO_PERMSSN, 27
	.set IO_BUFFER, 32
	.set IO_REQCOUNT, 36
	.set IO_POSMODE, 44
	.set IO_POSOFFSET, 46
	.set FS_WR_PERM, 2
	.set FS_FROM_START, 1
	.set DUP_FN_ERR, -48
