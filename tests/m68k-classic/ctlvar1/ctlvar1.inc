| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the control variant fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of tools/classic-gen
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
	.set _GetDialogItem, 0xA98D
	.set _NewControl, 0xA954
	.set _GetControlVariant, 0xA809
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _Write, 0xA003
	.set _Close, 0xA001

	.set SEL_GET_STD_FILTER, 0x0203
	.set SEL_SET_DEFAULT_ITEM, 0x0304
	.set KEY_DOWN, 3

| The jump table: one routine in segment 1.
	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

	.set G_QD_THEPORT, -4
	.set G_RECORD, -192		| the result record, RECORD_SIZE bytes
	.set G_PB, -320			| an HFS parameter block, 128 bytes
	.set G_DIALOG, -328
	.set G_TYPE, -330
	.set G_ITEM, -334		| a handle
	.set G_BOX, -342
	.set BELOW_A5, 342
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The result record, written big-endian to the file CTV1.result.
	.set R_MAGIC, 0			| 'CTV1'
	.set R_PUSH, 4			| word: GetControlVariant of a control of procID 0
	.set R_CHECK, 6			| of procID 1
	.set R_RADIO, 8			| of procID 2
	.set R_ITEM, 10			| of the check box of the dialog's item list
	.set RECORD_SIZE, 12
	.set RECORD_MAGIC, 0x43545631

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
