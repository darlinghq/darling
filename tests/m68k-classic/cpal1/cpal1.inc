| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the cpal1 fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of tools/classic-gen
| (Multiversal, MIT); frames follow Inside Macintosh volume I "Using Assembly Language" (I-90, I-91).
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
	.set _InitCursor, 0xA850
	.set _NewWindow, 0xA913
	.set _NewPalette, 0xAA91
	.set _CopyPalette, 0xAAA1
	.set _DisposePalette, 0xAA93
	.set _GetEntryColor, 0xAA9B
	.set _SetEntryColor, 0xAA9C
	.set _GetEntryUsage, 0xAA9D
	.set _SetEntryUsage, 0xAA9E

| The jump table: A5 offset of the table (CODE 0 header), one 8-byte entry (main, segment 1).
	.set JT_OFFSET, 32
	.set JT_LENGTH, 8
| The A5 world. Below A5: the QuickDraw globals InitGraf fills (130 bytes, ending with thePort at -4(A5)), then the application's.
	.set G_QD_THEPORT, -4
	.set G_RECORD, -176		| the result record, RECORD_SIZE bytes
	.set G_WINDOW, -180		| long: the window
	.set G_PB, -328			| an HFS parameter block, 128 bytes
	.set BELOW_A5, 336
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH
| The result record, written big-endian to the file CPAL1.result.
	.set R_MAGIC, 0			| 'CPL1'
	.set R_RED, 4			| word: the red of entry 2 of the destination after CopyPalette (0x1234)
	.set R_GREEN, 6			| word: the green (0x5678)
	.set R_BLUE, 8			| word: the blue (0x9ABC)
	.set R_USAGE, 10		| word: the usage (pmAnimated, 4)
	.set R_TOL, 12			| word: the tolerance (0x00FF)
	.set R_RED3, 14			| word: the red of entry 3 of the destination (0x1111, the second entry copied)
	.set R_CLAMP, 16		| word: the red of entry 3 after a copy of 10 entries from entry 0 (0x2222: only the one entry that fits)
	.set R_UNTOUCHED, 18		| word: the red of entry 0 of the destination (0: not written)
	.set R_DONE, 20			| word: 1 once every call has returned
	.set G_PAL2, -186
	.set G_RGB, -190		| 6 bytes: an RGBColor
	.set G_RGB2, -196		| 6 bytes: another
	.set G_USAGE, -198		| word
	.set G_TOL, -200		| word
	.set RECORD_SIZE, 32
	.set RECORD_MAGIC, 0x43504C31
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
