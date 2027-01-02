| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the partition fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of tools/classic-gen
| (Multiversal, MIT); frames follow Inside Macintosh volume I "Using Assembly Language"; the QDExtensions selectors are Multiversal's.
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
	.set _MaxApplZone, 0xA063
	.set _FreeMem, 0xA01C
	.set _OpenPort, 0xA86F
	.set _OpenCPort, 0xAA00
	.set _SetRect, 0xA8A7
	.set _QDExtensions, 0xAB1D

	.set SEL_NEWGWORLD, 0x00160000
	.set SEL_DISPOSEGWORLD, 0x00040004

	.set LM_APPLLIMIT, 0x130
	.set LM_APPLZONE, 0x2AA

	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

	.set G_QD_THEPORT, -4
	.set G_RECORD, -240		| the result record, RECORD_SIZE bytes (below the 206 bytes of QuickDraw globals under A5)
	.set G_GW, -244			| long: a GWorldPtr
	.set G_RECT, -252		| a Rect
	.set G_PB, -380			| an HFS parameter block, 128 bytes
	.set G_PORT, -488		| a GrafPort, 108 bytes
	.set G_CPORT, -596		| a CGrafPort, 108 bytes
	.set BELOW_A5, 596
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The result record, written big-endian to the file PARTITION1.result.
	.set R_MAGIC, 0			| 'PRT1'
	.set R_ZONE, 4			| long: ApplLimit - ApplZone after MaxApplZone
	.set R_FREE0, 8			| long: FreeMem after MaxApplZone
	.set R_FREE1, 12		| long: FreeMem after OpenPort
	.set R_FREE2, 16		| long: FreeMem after OpenCPort
	.set R_ERR_SMALL, 20		| word: NewGWorld's result for 256 x 256 at 8 bits (64 KiB of pixels)
	.set R_ERR_BIG, 22		| word: NewGWorld's result for 1024 x 1024 at 8 bits (1 MiB, more than the partition)
	.set R_FREE3, 24		| long: FreeMem after the small world
	.set R_FREE4, 28		| long: FreeMem after it was disposed of
	.set RECORD_SIZE, 32
	.set RECORD_MAGIC, 0x50525431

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
