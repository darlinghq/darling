| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the window portBits fixture coverbits1 (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of tools/classic-gen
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
	.set _NewWindow, 0xA913
	.set _SetPort, 0xA873
	.set _EraseRect, 0xA8A3
	.set _PaintRect, 0xA8A2
	.set _GetPixel, 0xA865
	.set _SetPortBits, 0xA875
	.set _OpenPort, 0xA86F
	.set _CopyBits, 0xA8EC

| The jump table: one routine in segment 1.
	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

| The A5 world. The QuickDraw globals end with thePort at -4(A5) and begin at -130.
	.set G_QD_THEPORT, -4
	.set G_QD_SCREENBITS, -126
	.set G_RECORD, -170		| the result record, RECORD_SIZE bytes (the QuickDraw globals fill -130 to -4)
	.set G_PB, -300			| an HFS parameter block, 128 bytes
	.set G_WIN, -304		| long: the window
	.set G_WIN2, -308		| long: the window in front of it
	.set G_BMA, -320		| two BitMap records, 14 bytes each
	.set G_BMB, -336
	.set G_PORT, -448		| a GrafPort of the program, 108 bytes
	.set G_A, -1024			| the pixels of the two BitMaps: 64 by 64, 8 bytes a row
	.set G_B, -1536
	.set BELOW_A5, 1600
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The result record, written big-endian to the file COVERBIT.result: 16 pixels (a word) of the screen's memory at the top left of the window
	.set R_MAGIC, 0			| 'CBT1'
	.set R_STAGE, 4			| word: the number of the last check that was reached
	.set R_OWN, 6			| word: after a copy of A with the port of the window current
	.set R_A, 8			| word: after a copy of B, the port of the program (which draws into A) current
	.set R_B, 10			| word: after a copy of A, that port current
	.set R_AGAIN, 12		| word: after a copy of B, that port drawing into B
	.set R_WINPIX, 14		| word: GetPixel of the window at (1, 0) then (B: 0x0100)
	.set R_OVER, 16			| word: of the screen, where another window covers the first one, after a copy of A into the first one's portBits
	.set R_OVERPIX, 18		| word: GetPixel of the covering window there, at the second pixel (A: 0)
	.set R_BAR, 20			| word: of the menu bar's eighth row, after a copy of B into the portBits, above the window
	.set RECORD_SIZE, 24
	.set RECORD_MAGIC, 0x43425431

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
