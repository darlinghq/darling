| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the standard filter fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of tools/classic-gen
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
	.set _DialogDispatch, 0xAA68	| the selector in D0
	.set _PostEvent, 0xA02F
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
	.set G_PROC, -324		| the standard filter procedure
	.set G_DIALOG, -328
	.set G_ITEM, -330
	.set G_EVENT, -346		| an event record, 16 bytes
	.set BELOW_A5, 346
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The result record, written big-endian to the file SFP1.result.
	.set R_MAGIC, 0			| 'SFP1'
	.set R_ERR, 4			| word: the result of GetStdFilterProc
	.set R_PROC, 6			| long: the procedure it gave
	.set R_RETURN, 10		| byte: what the procedure answered for a Return key
	.set R_RETURN_ITEM, 12		| word: the item it hit
	.set R_LETTER, 14		| byte: what it answered for the letter a
	.set R_MODAL_ITEM, 16		| word: the item of ModalDialog with that procedure, after a posted Return
	.set RECORD_SIZE, 18
	.set RECORD_MAGIC, 0x53465031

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
