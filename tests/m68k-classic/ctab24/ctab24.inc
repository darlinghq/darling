| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the color table handle fixture ctab24 (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of
| tools/classic-gen (Multiversal, MIT); record offsets follow Inside Macintosh: Imaging With QuickDraw (ColorTable) and Memory (handles).
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _Write, 0xA003
	.set _Close, 0xA001
	.set _InitGraf, 0xA86E
	.set _InitFonts, 0xA8FE
	.set _InitWindows, 0xA912
	.set _GetCTable, 0xAA18
	.set _DisposeCTable, 0xAA24
	.set _GetHandleSize, 0xA025
	.set _SetHandleSize, 0xA024
	.set _HGetState, 0xA069
	.set _HLock, 0xA029
	.set _HUnlock, 0xA02A
	.set _StripAddress, 0xA055
	.set MEM_ERR, 0x0220		| low memory: MemErr

	.set CT_SIZE, 6			| ColorTable.ctSize
	.set CT_TABLE, 8		| ColorTable.ctTable

	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

	.set G_QD_THEPORT, -4
	.set G_RECORD, -260		| the result record, RECORD_SIZE bytes (below the 206 bytes of QuickDraw globals under A5)
	.set G_PB, -390			| an HFS parameter block, 128 bytes
	.set BELOW_A5, 400
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The result record, written big-endian to the file CTAB24.result. For each of the two tables (T1: GetCTable(130), the application's 'clut'
| 130 of 4 entries; T2: GetCTable(8), the standard table of 256 entries) at T1 and T2:
	.set T_HANDLE, 0		| long: the handle
	.set T_MASTER, 4		| long: the master pointer as it is in memory
	.set T_SIZE, 8			| long: GetHandleSize
	.set T_SIZE_ERR, 12		| word: MemErr after it
	.set T_STATE, 14		| word: HGetState's flags byte (in the low byte)
	.set T_LOCKED, 16		| word: HGetState's flags byte after HLock
	.set T_CTSIZE, 18		| word: ctSize, read through the handle
	.set T_RED1, 20			| word: the red of entry 1
	.set T_GROW_ERR, 22		| word: MemErr of SetHandleSize to 16 more bytes (after HUnlock)
	.set T_GROWN, 24		| long: GetHandleSize afterwards
	.set T_DISPOSE_ERR, 28		| word: MemErr after DisposeCTable
	.set T_LENGTH, 30
	.set R_MAGIC, 0			| 'CTB1'
	.set R_STAGE, 4			| word
	.set T1, 6
	.set T2, T1 + T_LENGTH
	.set RECORD_SIZE, T2 + T_LENGTH + 2
	.set RECORD_MAGIC, 0x43544231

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
