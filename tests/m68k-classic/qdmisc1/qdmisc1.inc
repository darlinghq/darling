| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the QuickDraw routines fixture qdmisc1 (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of tools/classic-gen (Multiversal,
| MIT); frames follow Inside Macintosh volume I "Using Assembly Language" (I-90, I-91): a Point is passed by value as one long (v then h).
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
	.set _NewWindow, 0xA913
	.set _SetPort, 0xA873
	.set _EraseRect, 0xA8A3
	.set _PaintRect, 0xA8A2
	.set _Pt2Rect, 0xA8AC
	.set _GetPixel, 0xA865
	.set _StuffHex, 0xA866

| The jump table: one routine in segment 1.
	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

| The A5 world. The QuickDraw globals end with thePort at -4(A5) and begin at -130.
	.set G_QD_THEPORT, -4
	.set G_RECORD, -170		| the result record, RECORD_SIZE bytes (the QuickDraw globals fill -130 to -4)
	.set G_PB, -300			| an HFS parameter block, 128 bytes
	.set BELOW_A5, 304
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The result record, written big-endian to the file QDMISC1.result.
	.set R_MAGIC, 0			| 'QDM1'
	.set R_STAGE, 4			| word: the number of the last check that was reached
	.set R_PIX, 8			| 4 bytes: GetPixel at (15, 15) inside the painted rectangle (1), (30, 30) and (9, 15) outside it (0), (-5, -5) outside the port (0)
	.set R_RECT, 12			| 4 words: Pt2Rect of the points (h 10, v 40) and (h 30, v 20): top 20, left 10, bottom 40, right 30
	.set R_HEX, 20			| 4 bytes: StuffHex of "FF00 aa55" (the space is skipped)
	.set RECORD_SIZE, 24
	.set RECORD_MAGIC, 0x51444D31

	.set PB_SIZE, 128
	.set IO_RESULT, 16
	.set IO_NAMEPTR, 18
	.set IO_REFNUM, 24
	.set IO_PERMSSN, 27
	.set IO_BUFFER, 32
	.set IO_REQCOUNT, 36
	.set IO_POSMODE, 44
	.set IO_POSOFFSET, 46
	.set FS_WR_PERM, 2
	.set FS_FROM_START, 1
	.set DUP_FN_ERR, -48
