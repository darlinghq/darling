| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the volume size fixture (our own source, GNU as syntax for m68k-elf).
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _HGetVInfo, 0xA207
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _Write, 0xA003
	.set _Close, 0xA001

	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH
	.set BELOW_A5, 520

	.set G_RECORD, -32
	.set G_PB, -200
	.set PB_SIZE, 128
| offsets in the parameter block (Inside Macintosh: Files)
	.set IO_NAMEPTR, 18
	.set IO_VREFNUM, 22
	.set IO_REFNUM, 24
	.set IO_VOLINDEX, 28
	.set IO_REQCOUNT, 36
	.set IO_BUFFER, 32
	.set IO_PERMSSN, 27
	.set IO_VNMALBLKS, 46
	.set IO_VALBLKSIZ, 48
	.set IO_VFRBLK, 62
| the result record, big-endian, in the file VSIZE1.result: magic, error, blocks, block size, free blocks
	.set RECORD_SIZE, 14
