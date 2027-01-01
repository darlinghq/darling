| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the pixmap24 fixture (our own source, GNU as syntax for m68k-elf). Trap words: Inside Macintosh volume V and Imaging With
| QuickDraw (NewPixMap, DisposPixMap), Inside Macintosh: Memory (GetHandleSize, StripAddress); frames follow Inside Macintosh volume I
| "Using Assembly Language" (I-90, I-91).
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _Write, 0xA003
	.set _Close, 0xA001
	.set _InitGraf, 0xA86E
	.set _NewPixMap, 0xAA03
	.set _DisposPixMap, 0xAA04
	.set _GetHandleSize, 0xA025
	.set _StripAddress, 0xA055

| The jump table: one routine in segment 1.
	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

| The A5 world. The QuickDraw globals end with thePort at -4(A5) (Imaging With QuickDraw, Table 2-1).
	.set G_QD_THEPORT, -4
	.set G_RECORD, -192		| the result record, RECORD_SIZE bytes
	.set G_PB, -320			| an HFS parameter block, 128 bytes
	.set BELOW_A5, 320
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| PixMap fields (Imaging With QuickDraw, "Color QuickDraw", the PixMap record)
	.set PM_PIXELSIZE, 32
	.set PM_TABLE, 42
	.set PIXMAP_SIZE, 50

| The result record, written big-endian to the file PXM1.result.
	.set R_MAGIC, 0			| 'PXM1'
	.set R_HANDLE, 4		| long: the handle NewPixMap returned
	.set R_MASTER, 8		| long: its master pointer, through _StripAddress
	.set R_SIZE, 12			| long: _GetHandleSize of it
	.set R_TABLE, 16		| long: pmTable, the handle of the pixel map's colour table
	.set R_TMASTER, 20		| long: its master pointer, through _StripAddress
	.set R_TSIZE, 24		| long: _GetHandleSize of it
	.set R_PIXELSIZE, 28		| word: pixelSize of the new pixel map
	.set RECORD_SIZE, 32
	.set RECORD_MAGIC, 0x50584D31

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
