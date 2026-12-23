| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the moved color port fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of
| tools/classic-gen (Multiversal, MIT); the offsets of the records are those of Inside Macintosh: Imaging With QuickDraw (CGrafPort,
| PixMap, GDevice).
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
	.set _OpenCPort, 0xAA00
	.set _CloseCPort, 0xA87D
	.set _PortSize, 0xA876
	.set _MovePortTo, 0xA877
	.set _SetOrigin, 0xA878
	.set _CopyBits, 0xA8EC
	.set _GetMainDevice, 0xAA2A

	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

	.set G_QD_THEPORT, -4
	.set G_RECORD, -304		| the result record, RECORD_SIZE bytes (below the 206 bytes of QuickDraw globals under A5)
	.set G_PORT, -420		| the program's own CGrafPort, 108 bytes
	.set G_SRC, -436		| the source BitMap, 14 bytes
	.set G_SRCDATA, -470		| its pixels: 16 rows of 2 bytes
	.set G_PB, -600			| an HFS parameter block, 128 bytes
	.set G_BASE, -604		| long: the base address of the main device's pixel map
	.set G_ROWBYTES, -606		| word
	.set G_DEPTH, -608		| word
	.set BELOW_A5, 608
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

	.set PORT_PIXMAP, 2		| CGrafPort.portPixMap, the PixMapHandle (where a GrafPort has portBits)
	.set PORT_RECT, 16		| CGrafPort.portRect
	.set PM_ROWBYTES, 4
	.set PM_BOUNDS, 6
	.set PM_PIXELSIZE, 32
	.set GD_PMAP, 22		| GDevice.gdPMap

	.set PORT_LEFT, 48		| where the port is moved to (global), and its size
	.set PORT_TOP, 74
	.set PORT_WIDTH, 64
	.set PORT_HEIGHT, 32

| The result record, written big-endian to the file CPORTMOVE1.result.
	.set R_MAGIC, 0			| 'CPM1'
	.set R_BTOP, 4			| word: top of portPixMap^^.bounds after MovePortTo
	.set R_BLEFT, 6			| word: its left
	.set R_PRTOP, 8			| word: top of portRect
	.set R_PRLEFT, 10		| word: its left
	.set R_DEPTH, 12		| word: pixelSize of the main device's pixel map
	.set R_INWHITE, 14		| long: the screen pixel at the port's local (8, 8) after copying white there
	.set R_INBLACK, 18		| long: the same pixel after copying black there
	.set R_ORGBEFORE, 22		| long: the screen pixel at global (8, 8) before both copies
	.set R_ORGAFTER, 26		| long: and after them
	.set R_DONE, 30			| word: 1 when the program reached its end
	.set RECORD_SIZE, 48
	.set RECORD_MAGIC, 0x43504D31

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
