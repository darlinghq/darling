| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the setvinfo1 fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of tools/classic-gen (Multiversal, MIT).
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _HFSDispatch, 0xA260
	.set SELECTOR_SETVINFO, 11
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _Write, 0xA003
	.set _Close, 0xA001

	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH
	.set BELOW_A5, 440

	.set G_RECORD, -64
	.set G_RECT, -72
	.set G_PB, -260

	.set PB_SIZE, 128
| The result record, big-endian, in the file SETVINFO1.result.
	.set R_MAGIC, 0			| 'SVI1'
	.set R_OK, 4			| word: the result of PBSetVInfo for the startup volume (noErr)
	.set R_BAD, 6			| word: the result for a volume that is not there (nsvErr, -35)
	.set R_CRDATE, 8		| long: ioVCrDate of the record after the first call (what the program put in it)
	.set RECORD_SIZE, 12
	.set RECORD_MAGIC, 0x53564931
	.set NSV_ERR, -35

	.set IO_VREFNUM, 22
	.set IO_VCRDATE, 30
	.set IO_NAMEPTR, 18
	.set IO_PERMSSN, 27
	.set IO_BUFFER, 32
	.set IO_REQCOUNT, 36
	.set IO_POSMODE, 44
	.set IO_POSOFFSET, 46
	.set FS_WR_PERM, 2
	.set FS_FROM_START, 1
	.set DUP_FN_ERR, -48
