| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the appfiles1 fixture (our own source, GNU as syntax for m68k-elf).
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _Read, 0xA002
	.set _Write, 0xA003
	.set _Close, 0xA001
	.set AppParmHandle, 0xAEC

	.set JT_OFFSET, 32
	.set JT_LENGTH, 8
| The result record, written big-endian to the file APPFILES1.result
	.set R_MAGIC, 0			| 'APF1'
	.set R_MESSAGE, 4		| word: appOpen (0) or appPrint (1)
	.set R_COUNT, 6			| word: the number of files
	.set R_FIRST, 8			| the files, at most MAX_ITEMS
	.set I_OPEN, 0			| word: _HOpen with the file's working directory and name
	.set I_TYPE, 2			| long: the file type
	.set I_TEXT, 6			| 8 bytes read from the file
	.set I_NAME, 14		| 32 bytes: the name, a Pascal string
	.set ITEM_SIZE, 46
	.set MAX_ITEMS, 4
	.set RECORD_SIZE, 192
	.set RECORD_MAGIC, 0x41504631
| A5 globals
	.set G_RECORD, -192
	.set G_PB, -320
	.set BELOW_A5, 320
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH
	.set PB_SIZE, 128
	.set IO_NAMEPTR, 18
	.set IO_VREFNUM, 22
	.set IO_PERMSSN, 27
	.set IO_BUFFER, 32
	.set IO_REQCOUNT, 36
	.set IO_POSMODE, 44
	.set IO_POSOFFSET, 46
	.set FS_RD_PERM, 1
	.set FS_WR_PERM, 2
	.set FS_FROM_START, 1
	.set DUP_FN_ERR, -48
