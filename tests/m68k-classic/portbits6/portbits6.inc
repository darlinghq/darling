| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the window port fixture portbits6 (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of tools/classic-gen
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
	.set _LocalToGlobal, 0xA870

| The jump table: one routine in segment 1.
	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

| The A5 world. The QuickDraw globals end with thePort at -4(A5) and begin at -130.
	.set G_QD_THEPORT, -4
	.set G_SCR, -126			| qd.screenBits: baseAddr (long), rowBytes (word at +4), bounds (top, left at +6, +8)
	.set G_RECORD, -190		| the result record, RECORD_SIZE bytes (the QuickDraw globals fill -130 to -4)
	.set G_PB, -330			| an HFS parameter block, 128 bytes
	.set G_PT, -334			| a Point: v, h
	.set BELOW_A5, 340
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The result record, written big-endian to the file PORTBITS6.result.
	.set R_MAGIC, 0			| 'PBT6'
	.set R_STAGE, 4			| word: the number of the last check that was reached
	.set R_BASE, 8			| long: portBits.baseAddr of the window's port, as the program reads it at offset 2 of the port
	.set R_ROWBYTES, 12		| word: portBits.rowBytes (offset 6)
	.set R_BOUNDS, 14		| 4 words: portBits.bounds (offset 8): top, left, bottom, right
	.set R_BEFORE, 22		| word: GetPixel at local (20, 30) of the cleared window, high byte (0)
	.set R_WRITTEN, 24		| word: GetPixel at (20, 30) after the program set that bit in the pixels itself, at the address portBits gives (0x0100)
	.set R_PAINTED, 26		| word: the bit at local (50, 40) read from the pixels at the address portBits gives, after PaintRect painted it (0x0100)
	.set R_LAST, 28			| word: the bit at local (60, 40), outside the painted rectangle (0)
	.set R_SCRBASE, 32		| long: qd.screenBits.baseAddr (the classic screen: the same memory as portBits.baseAddr)
	.set R_VIA_PORT, 36		| word: the bit that the program set through portBits, read through qd.screenBits at the global position of (20, 30) (0x0100)
	.set R_VIA_SCR, 38		| word: GetPixel at local (70, 30) after the program set that bit through qd.screenBits (0x0100)
	.set R_PAINT_SCR, 40		| word: the bit PaintRect painted at local (50, 40), read through qd.screenBits (0x0100)
	.set RECORD_SIZE, 44
	.set RECORD_MAGIC, 0x50425436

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
