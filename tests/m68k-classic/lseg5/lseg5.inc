| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the fixture lseg5, segments in a second resource file (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of
| tools/classic-gen (Multiversal, MIT); frames follow Inside Macintosh volume I "Using Assembly Language" (I-90, I-91).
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
	.set _OpenResFile, 0xA997

| The jump table: A5 offset of the table (CODE 0 header), 8-byte entries: entry 0 is main (segment 1), entry n the routine of segment n + 1.
	.set JT_OFFSET, 32
	.set SEGMENTS, 2		| segments 2 and 3
	.set JT_ENTRIES, 1 + SEGMENTS
	.set JT_LENGTH, JT_ENTRIES * 8
	.set SEG_BYTES, 64
	.set HEADER_SIZE, 4

| The A5 world. Below A5: the QuickDraw globals InitGraf fills (130 bytes, ending with thePort at -4(A5)), then the application's.
	.set G_QD_THEPORT, -4
	.set G_RECORD, -176		| the result record, RECORD_SIZE bytes
	.set G_WINDOW, -180		| long: the window
	.set G_PB, -328			| an HFS parameter block, 128 bytes
	.set BELOW_A5, 336
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The result record, written big-endian to the file LSG5.result.
	.set R_MAGIC, 0			| 'LSG5'
	.set R_WINDOW, 4		| word: the reference number of the second file (-1: not opened)
	.set R_LOADED, 6		| word: how many of the segments returned their number
	.set R_SUM, 8			| word: the sum of what the segments returned
	.set R_RETURNED, 10		| word: 1 after the last segment
	.set RECORD_SIZE, 32
	.set RECORD_MAGIC, 0x4C534735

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
