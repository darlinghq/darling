| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the getauxwin1 fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of tools/classic-gen
| (Multiversal, MIT).
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _NewCWindow, 0xAA45
	.set _GetAuxWin, 0xAA42
	.set _DisposeWindow, 0xA914
	.set _GetWRefCon, 0xA917

	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _Write, 0xA003
	.set _Close, 0xA001

	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

	.set G_RECORD, -300		| the result record, RECORD_SIZE bytes
	.set G_AW, -76			| an AuxWinHandle (GetAuxWin's VAR)
	.set G_RECT, -72		| a Rect
	.set G_PB, -208
	.set BELOW_A5, 420
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The result record, big-endian, in the file GETAUXWIN1.result.
	.set R_MAGIC, 0			| 'GAW1'
	.set R_WINDOW, 4		| long: the WindowPtr NewCWindow gave (not NIL)
	.set R_RESULT, 8		| word: GetAuxWin's result (FALSE: the window has no record of its own)
	.set R_HANDLE, 12		| long: the AuxWinHandle it gave
	.set R_NEXT, 16			| long: awNext of the record (NIL)
	.set R_OWNER, 20		| long: awOwner of the record (NIL: it is the default one)
	.set R_CTAB, 24			| long: awCTable of the record (a handle)
	.set R_TABLE, 28		| 48 bytes: the color table (header and five entries)
	.set R_HANDLE2, 76		| long: the handle a second call gave (the same)
	.set R_RESULT2, 80		| word: the second result
	.set RECORD_SIZE, 84
	.set RECORD_MAGIC, 0x47415731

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
