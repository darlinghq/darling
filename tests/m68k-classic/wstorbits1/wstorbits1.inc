| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the window-storage BitMap fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of
| tools/classic-gen (Multiversal, MIT); the offsets of the records are those of Inside Macintosh volume I (GrafPort, WindowRecord, QDProcs).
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
	.set _CloseWindow, 0xA92D
	.set _SetPort, 0xA873
	.set _GetPort, 0xA874
	.set _ClipRect, 0xA87B
	.set _EraseRect, 0xA8A3
	.set _CopyBits, 0xA8EC
	.set _GetPixel, 0xA865
	.set _SetStdProcs, 0xA8EA

	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

	.set G_QD_THEPORT, -4
	.set G_RECORD, -304		| the result record, RECORD_SIZE bytes (below the 206 bytes of QuickDraw globals under A5)
	.set G_WIN, -308		| long: the WindowPtr NewWindow gave
	.set G_GOT, -312		| long: the port GetPort gave
	.set G_BITSCALLS, -314		| word: calls of the bits procedure
	.set G_PROCS, -400		| the QDProcs record, 80 bytes
	.set G_WREC, -560		| the window's storage, a WindowRecord of 156 bytes
	.set G_OFF, -580		| the BitMap of the black block, 14 bytes
	.set G_PIX, -600		| its pixels: 8 rows of 2 bytes
	.set G_PB, -728			| an HFS parameter block, 128 bytes
	.set BELOW_A5, 728
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

	.set PORTBITS, 2
	.set GRAFPROCS, 104
	.set P_BITS, 32

| The result record, written big-endian to the file WSTORBITS1.result.
	.set R_MAGIC, 0			| 'WSB1'
	.set R_STORAGE, 4		| word: 1 when NewWindow gave the storage back as the WindowPtr
	.set R_INSIDE, 6		| word: 1 when a pixel of the block inside the clipRgn is black
	.set R_OUTSIDE, 8		| word: 1 when a pixel of the block outside the clipRgn is black
	.set R_BITSCALLS, 10		| word: calls of the port's bits procedure by the second CopyBits
	.set R_DRAWN, 12		| word: 1 when the block of the second CopyBits is black (its bits procedure draws nothing)
	.set R_DONE, 14			| word: 1 at the end
	.set RECORD_SIZE, 32
	.set RECORD_MAGIC, 0x57534231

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
