| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the window port fixture portbits2 (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of tools/classic-gen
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
	.set _SetOrigin, 0xA878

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

| The result record, written big-endian to the file PORTBITS2.result.
	.set R_MAGIC, 0			| 'PBT2'
	.set R_STAGE, 4			| word: the number of the last check that was reached
	.set R_BASE, 8			| long: portBits.baseAddr of the window's port, as the program reads it at offset 2 of the port
	.set R_ROWBYTES, 12		| word: portBits.rowBytes (offset 6)
	.set R_BOUNDS0, 14		| 4 words: portBits.bounds (offset 8) of the new window: top, left, bottom, right
	.set R_BEFORE, 22		| word: GetPixel at local (80, 70) of the cleared window, high byte (0)
	.set R_WRITTEN, 24		| word: GetPixel at (80, 70) after the program set that bit in the pixels itself, at the address portBits gives (0x0100)
	.set R_PAINTED, 26		| word: the bit at local (100, 90) read from the pixels at the address portBits gives, after PaintRect painted it (0x0100)
	.set R_LAST, 28			| word: the bit at local (110, 90), outside the painted rectangle (0)
	.set R_BOUNDS, 30		| 4 words: portBits.bounds after SetOrigin(60, 50), which moves them by 50 down and 60 right with the port rectangle
	.set RECORD_SIZE, 40
	.set RECORD_MAGIC, 0x50425432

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
