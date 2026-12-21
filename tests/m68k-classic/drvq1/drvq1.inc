| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the drvq1 fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of tools/classic-gen
| (Multiversal, MIT).
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4

	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _Write, 0xA003
	.set _Close, 0xA001

	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

	.set G_RECORD, -300		| the result record, RECORD_SIZE bytes (below the 206 bytes of QuickDraw globals under A5)
	.set G_PB, -428
	.set BELOW_A5, 428
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

	.set LM_DRVQHDR, 0x308		| the global DrvQHdr: qFlags (word), qHead, qTail (longs)

| The result record, big-endian, in the file DRVQ1.result.
	.set R_MAGIC, 0			| 'DRQ1'
	.set R_HEAD, 4			| long: qHead
	.set R_TAIL, 8			| long: qTail
	.set R_QTYPE, 12		| word: qType of the first element
	.set R_DRIVE, 14		| word: dQDrive
	.set R_REFNUM, 16		| word: dQRefNum
	.set R_FSID, 18			| word: dQFSID
	.set R_SIZE, 20			| long: dQDrvSz and dQDrvSz2
	.set RECORD_SIZE, 24
	.set RECORD_MAGIC, 0x44525131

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
