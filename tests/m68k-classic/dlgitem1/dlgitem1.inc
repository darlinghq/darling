| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the dlgitem1 fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of tools/classic-gen (Multiversal, MIT).
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _NewDialog, 0xA97D
	.set _DisposDialog, 0xA983
	.set _DrawDialog, 0xA981
	.set _GetDialogItem, 0xA98D
	.set _SetDialogItem, 0xA98E
	.set _PtrToHand, 0xA9E3
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _Write, 0xA003
	.set _Close, 0xA001

	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH
	.set BELOW_A5, 440

	.set G_RECORD, -64
	.set G_RECT, -72
	.set G_CALLS, -78		| word: how many times the user item procedure ran
	.set G_ITEM, -80		| word: the item number it got at its last call
	.set G_BOX, -88
	.set G_ITEMH, -92		| long: the handle GetDialogItem gave
	.set G_TYPE, -94		| word: the item type GetDialogItem gave
	.set G_PB, -260

	.set PB_SIZE, 128
| The result record, big-endian, in the file DLGITEM1.result.
	.set R_MAGIC, 0			| 'DLI1'
	.set R_DIALOG, 4		| long: the DialogPtr NewDialog gave (not NIL)
	.set R_PROC, 8			| long: the user item procedure the program gave SetDialogItem
	.set R_GOT, 12			| long: the item GetDialogItem gave back
	.set R_TYPE, 16			| word: the item type GetDialogItem gave back (userItem, 0)
	.set R_CALLS, 18		| word: how many times the procedure ran in all
	.set R_ITEM, 20			| word: the item number it got at its last call
	.set RECORD_SIZE, 22
	.set RECORD_MAGIC, 0x444C4931

	.set IO_NAMEPTR, 18
	.set IO_PERMSSN, 27
	.set IO_BUFFER, 32
	.set IO_REQCOUNT, 36
	.set IO_POSMODE, 44
	.set IO_POSOFFSET, 46
	.set FS_WR_PERM, 2
	.set FS_FROM_START, 1
	.set DUP_FN_ERR, -48
