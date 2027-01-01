| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the modal filter fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of tools/classic-gen
| (Multiversal, MIT); frames follow Inside Macintosh volume I "Using Assembly Language" (I-90, I-91).
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _InitGraf, 0xA86E
	.set _InitFonts, 0xA8FE
	.set _InitWindows, 0xA912
	.set _InitMenus, 0xA930
	.set _TEInit, 0xA9CC
	.set _InitDialogs, 0xA97B
	.set _GetNewDialog, 0xA97C
	.set _ModalDialog, 0xA991
	.set _NewPtrClear, 0xA31E
	.set _ShowWindow, 0xA915
	.set _TickCount, 0xA975
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _Write, 0xA003
	.set _Close, 0xA001


| The jump table: one routine in segment 1.
	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

	.set G_QD_THEPORT, -4
	.set G_RECORD, -192		| the result record, RECORD_SIZE bytes
	.set G_PB, -320			| an HFS parameter block, 128 bytes
	.set BELOW_A5, 346
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH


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

	.set G_DIALOG, -328
	.set G_ITEM, -330
	.set G_STORAGE, -336
	.set G_START, -340
	.set UPDATE_EVT, 6

| The result record, written big-endian to the file DFL1.result.
	.set R_MAGIC, 0			| 'DFL1'
	.set R_STORAGE, 4		| byte: GetNewDialog returned the storage it was given
	.set R_UPDATE, 5		| byte: the filter procedure got an update event
	.set R_MESSAGE, 6		| byte: its message was the dialog
	.set R_DIALOG, 7		| byte: theDialog was the dialog
	.set R_ITEM, 8			| word: the item ModalDialog returned
	.set RECORD_SIZE, 10
	.set RECORD_MAGIC, 0x44464C31
