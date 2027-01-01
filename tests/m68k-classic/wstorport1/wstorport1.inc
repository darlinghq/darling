| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the window-storage port fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of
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
	.set _GetPen, 0xA89A

	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

	.set G_QD_THEPORT, -4
	.set G_RECORD, -304		| the result record, RECORD_SIZE bytes (below the 206 bytes of QuickDraw globals under A5)
	.set G_WIN, -308		| long: the WindowPtr NewWindow gave
	.set G_GOT, -312		| long: the port GetPort gave
	.set G_BITSCALLS, -314		| word: calls of the bits procedure
	.set G_PEN, -318		| Point: what GetPen gave
	.set G_PROCS, -400		| the QDProcs record, 80 bytes
	.set G_WREC, -560		| the window's storage, a WindowRecord of 156 bytes
	.set G_OFF, -580		| the BitMap of the black block, 14 bytes
	.set G_PIX, -600		| its pixels: 8 rows of 2 bytes
	.set G_PB, -728			| an HFS parameter block, 128 bytes
	.set BELOW_A5, 728
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

	.set PORTBITS, 2
	.set PORTRECT, 16
	.set VISRGN, 24
	.set PNLOC, 48
	.set GRAFPROCS, 104
	.set P_BITS, 32

| The result record, written big-endian to the file WSTORPORT1.result.
	.set R_MAGIC, 0			| 'WSP1'
	.set R_STORAGE, 4		| word: 1 when NewWindow gave the storage back as the WindowPtr
	.set R_GETPORT, 6		| word: 1 when GetPort gave the storage that SetPort was given
	.set R_THEPORT, 8		| word: 1 when the thePort global holds the storage
	.set R_BITSCALLS, 10		| word: calls of the bits procedure stored through the storage, by one CopyBits
	.set R_KEPT, 12			| word: 1 when the storage's grafProcs still holds the program's record after the copy
	.set R_CLEARED, 14		| word: calls of the bits procedure after grafProcs was cleared again
	.set R_DRAWN, 16		| word: 1 when the copy made with no bits procedure drew the block
	.set R_PEN, 18			| word: 1 when GetPen gives the pen location stored through the storage
	.set R_DONE, 20			| word: 1 at the end
	.set R_SIZED, 22		| word: 1 when a port rectangle of a new size stored into the storage resized the window
	.set RECORD_SIZE, 32
	.set RECORD_MAGIC, 0x57535031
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
