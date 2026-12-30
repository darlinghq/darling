| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the setwincolor1 fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of tools/classic-gen
| (Multiversal, MIT).
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _NewCWindow, 0xAA45
	.set _SetWinColor, 0xAA41
	.set _NewControl, 0xA954
	.set _SetControlColor, 0xAA43
	.set _GetCRefCon, 0xA95A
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

	.set G_RECORD, -64
	.set G_RECT, -72		| a Rect
	.set G_PB, -208
	.set BELOW_A5, 420
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The result record, big-endian, in the file SETWINCOLOR1.result.
	.set R_MAGIC, 0			| 'SWC1'
	.set R_WINDOW, 4		| long: the WindowPtr NewCWindow gave (not NIL)
	.set R_CREFCON, 12		| long: GetCRefCon of a control after SetControlColor (0x0badcafe)
	.set R_REFCON, 8		| long: GetWRefCon of it after SetWinColor (0x12345678)
	.set RECORD_SIZE, 16
	.set RECORD_MAGIC, 0x53574331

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
