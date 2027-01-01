| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the dialog font fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of tools/classic-gen
| (Multiversal, MIT).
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
	.set _NewDialog, 0xA97D
	.set _NewHandle, 0xA122

	.set DlgFont, 0xAFA		| word: the font of the dialogs made afterwards (Multiversal; Inside Macintosh volume I, SetDAFont)
	.set GP_TXFONT, 68		| txFont in a GrafPort and a CGrafPort (Inside Macintosh volume I and Imaging With QuickDraw)

| The jump table: one routine in segment 1.
	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

	.set G_QD_THEPORT, -4
	.set G_RECORD, -160		| the result record, RECORD_SIZE bytes
	.set G_PB, -300			| an HFS parameter block, 128 bytes
	.set BELOW_A5, 340
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The result record, written big-endian to the file DLGFONT1.result.
	.set R_MAGIC, 0			| 'DLF1'
	.set R_FONT0, 4			| word: txFont of the port of a dialog made before the global was set
	.set R_FONT4, 6			| word: after 4 was stored into the global
	.set R_FONT3, 8			| word: after 3 was stored
	.set R_FONT0A, 10		| word: after 0 was stored
	.set RECORD_SIZE, 12
	.set RECORD_MAGIC, 0x444C4631

	.set PB_SIZE, 128
	.set IO_NAMEPTR, 18
	.set IO_PERMSSN, 27
	.set IO_BUFFER, 32
	.set IO_REQCOUNT, 36
	.set IO_POSMODE, 44
	.set FS_WR_PERM, 2
	.set FS_FROM_START, 1
	.set DUP_FN_ERR, -48
