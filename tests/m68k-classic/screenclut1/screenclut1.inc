| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the screen colour table fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of tools/classic-gen
| (Multiversal, MIT); frames follow Inside Macintosh volume I "Using Assembly Language"; record offsets follow Inside Macintosh: Imaging With
| QuickDraw (GDevice, PixMap, ColorTable).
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
	.set _GetMainDevice, 0xAA2A
	.set _GetCTable, 0xAA18
	.set _StripAddress, 0xA055

	.set GD_PMAP, 22		| GDevice.gdPMap
	.set PM_PIXELSIZE, 32		| PixMap.pixelSize
	.set PM_TABLE, 42		| PixMap.pmTable
	.set CT_SIZE, 6			| ColorTable.ctSize
	.set CT_TABLE, 8		| ColorTable.ctTable, 8 bytes an entry: value, red, green, blue

	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

	.set G_QD_THEPORT, -4
	.set G_RECORD, -240		| the result record, RECORD_SIZE bytes (below the 206 bytes of QuickDraw globals under A5)
	.set G_PB, -368			| an HFS parameter block, 128 bytes
	.set BELOW_A5, 368
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The result record, written big-endian to the file SCLUT1.result
	.set R_MAGIC, 0			| 'SCL1'
	.set R_DEPTH, 4			| word: the main screen's pixelSize
	.set R_SIZE, 6			| word: the ctSize of its table
	.set R_NONBLACK, 8		| word: how many of its entries are not black
	.set R_ENTRY0, 10		| the RGB of its entry 0 (6 bytes)
	.set R_APP_SIZE, 16		| word: the ctSize of GetCTable(8)
	.set R_APP_NONBLACK, 18		| word: how many of the entries of GetCTable(8) are not black
	.set RECORD_SIZE, 20
	.set RECORD_MAGIC, 0x53434C31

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
