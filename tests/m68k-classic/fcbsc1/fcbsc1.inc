| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the fcbsc1 fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of tools/classic-gen (Multiversal, MIT).
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _HFSDispatch, 0xA260
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _Write, 0xA003
	.set _Close, 0xA001
	.set CurApRefNum, 0x900

	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

	.set G_RECORD, -64
	.set G_NAME, -352		| a Str255
	.set G_FCBPB, -480		| an FCBPBRec (128 bytes)
	.set G_PB, -608
	.set BELOW_A5, 640
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The result record, big-endian, in the file FCBSC1.result.
	.set R_MAGIC, 0			| 'FSC1'
	.set R_ERR, 4			| word: the result of PBGetFCBInfo on CurApRefNum
	.set R_NAME, 6			| 8 bytes: the name it gave (length and 7 characters)
	.set R_OPENERR, 14		| word: the result of PBHOpen of that name in the folder and volume it gave
	.set RECORD_SIZE, 16
	.set RECORD_MAGIC, 0x46534331

	.set PB_SIZE, 128
	.set IO_NAMEPTR, 18
	.set IO_VREFNUM, 22
	.set IO_DIRID, 48
	.set FCB_VREFNUM, 52		| ioFCBVRefNum of the FCBPBRec
	.set FCB_PARID, 58		| ioFCBParID
	.set FS_RD_PERM, 1
	.set IO_REFNUM, 24
	.set IO_FCBINDX, 28
	.set IO_PERMSSN, 27
	.set IO_BUFFER, 32
	.set IO_REQCOUNT, 36
	.set IO_POSMODE, 44
	.set IO_POSOFFSET, 46
	.set FS_WR_PERM, 2
	.set FS_FROM_START, 1
	.set DUP_FN_ERR, -48
