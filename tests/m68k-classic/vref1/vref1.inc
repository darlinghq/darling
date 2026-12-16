| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the vref1 fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of tools/classic-gen (Multiversal, MIT).
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _HFSDispatch, 0xA260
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
	.set BELOW_A5, 440

	.set G_RECORD, -64
	.set G_RECT, -72
	.set G_NAME, -300
	.set G_PB, -260

	.set PB_SIZE, 128
| The result record, big-endian, in the file VREF1.result.
	.set R_MAGIC, 0			| 'VRF1'
	.set R_VI1_ERR, 4		| word: HGetVInfo with vRefNum -1
	.set R_VI1_VREF, 6		| word: the vRefNum it answers
	.set R_VI1_ATRB, 8		| word: ioVAtrb
	.set R_VI2_ERR, 10		| word: HGetVInfo with vRefNum -100
	.set R_VI2_VREF, 12
	.set R_VI2_ATRB, 14
	.set R_CAT_ERR, 16		| word: GetCatInfo of the root folder (dirID 2) with vRefNum -1
	.set R_CAT_DIR, 18		| long: the directory ID it answers
	.set R_CREATE_ERR, 22		| word: HCreate with vRefNum -1 in the default folder
	.set R_OPEN_ERR, 24		| word: HOpen with vRefNum -1 of that file
	.set RECORD_SIZE, 26
	.set RECORD_MAGIC, 0x56524631

	.set IO_NAMEPTR, 18
	.set IO_REFNUM, 24
	.set IO_PERMSSN, 27
	.set IO_BUFFER, 32
	.set IO_REQCOUNT, 36
	.set IO_POSMODE, 44
	.set IO_POSOFFSET, 46
	.set FS_WR_PERM, 2
	.set FS_FROM_START, 1
	.set DUP_FN_ERR, -48
	.set IO_VREFNUM, 22
	.set IO_VATRB, 38
	.set IO_DIRINDEX, 28
	.set IO_DIRID, 48
