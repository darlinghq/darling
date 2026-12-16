| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the window port fixture portbits5 (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of tools/classic-gen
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
	.set _SetRect, 0xA8A7
	.set _SetPortBits, 0xA875

| The jump table: one routine in segment 1.
	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

| The A5 world. The QuickDraw globals end with thePort at -4(A5) and begin at -130.
	.set G_QD_THEPORT, -4
	.set G_RECORD, -170		| the result record, RECORD_SIZE bytes (the QuickDraw globals fill -130 to -4)
	.set G_PB, -300			| an HFS parameter block, 128 bytes
	.set BELOW_A5, 1300
	.set G_WS, -1200			| the storage of the window: a WindowRecord, 156 bytes
	.set G_BUF, -700		| 128 bytes: a 32 by 32 BitMap of 1 bit a pixel, 4 bytes a row
	.set G_BM, -560			| a BitMap record, 14 bytes
	.set G_SAVED, -540		| a copy of the window's portBits, 14 bytes
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The result record, written big-endian to the file PORTBITS5.result.
	.set R_MAGIC, 0			| 'PBT5'
	.set R_STAGE, 4			| word: the number of the last check that was reached
	.set R_BASE, 8			| long: portBits.baseAddr of the window's port as the window made it
	.set R_OFF_BASE, 12		| long: portBits.baseAddr while the port draws into the BitMap of the program (that BitMap's baseAddr)
	.set R_BACK_BASE, 16		| long: portBits.baseAddr after SetPortBits with the saved portBits of the window (R_BASE)
	.set R_OFF_PAINTED, 20		| word: the bit at (12, 15) of the BitMap of the program after PaintRect painted it there (0x0100)
	.set R_OFF_OUT, 22		| word: the bit at (25, 25) of that BitMap, outside the painted rectangle (0)
	.set R_WIN_UNTOUCHED, 24	| word: GetPixel at the window's local (12, 15), which was painted while the port drew into the BitMap (0)
	.set R_WIN_PAINTED, 26		| word: GetPixel at (65, 65) after the window's port was set back and PaintRect painted it (0x0100)
	.set RECORD_SIZE, 28
	.set RECORD_MAGIC, 0x50425435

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
