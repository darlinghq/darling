| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the old-record fixture pbrec1 (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of tools/classic-gen
| (Multiversal, MIT); frames follow Inside Macintosh volume I "Using Assembly Language" (I-90, I-91).
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _Open, 0xA000
	.set _Close, 0xA001
	.set _Write, 0xA003
	.set _Create, 0xA008
	.set _Delete, 0xA009
	.set _GetFInfo, 0xA00C
	.set _GetVol, 0xA014
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _HFSDispatch, 0xA260
	.set SEL_GETCATINFO, 9
	.set _InitGraf, 0xA86E

| The jump table: one routine in segment 1.
	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

| The A5 world. The QuickDraw globals end with thePort at -4(A5) and begin at -130.
	.set G_QD_THEPORT, -4
	.set G_HPB, -300		| an HFS parameter block, 128 bytes, for creating files and writing the result file
	.set G_PB, -560			| the old parameter block under test, SIZE bytes, followed by GUARD_SIZE guard bytes (256 bytes are cleared)
	.set G_RECORD, -620		| the result record, RECORD_SIZE bytes
	.set G_NAME, -720		| a Str31 buffer (32 bytes) followed by NAME_GUARD guard bytes
	.set BELOW_A5, 740
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH
	.set GUARD_SIZE, 128
	.set NAME_GUARD, 64
	.set GUARD_FILL, 0xA5

| The result record, written big-endian to the file PBREC1.result: the magic, the stage reached, and for each of six cases the error word, the number of
| guard bytes that changed and the longest name length byte the call left in the Str31 buffer.
	.set R_MAGIC, 0			| 'PBR1'
	.set R_STAGE, 4			| word: the number of the last stage that was reached
	.set R_OPEN, 6			| PBOpen of an existing file (a 50-byte record; the file is closed again)
	.set R_GETFINFO, 12		| PBGetFInfo by index until fnfErr (an 80-byte record, a Str31 name)
	.set R_GETCAT, 18		| PBGetCatInfo by index until fnfErr (a 108-byte record, a Str31 name)
	.set R_GETVOL, 24		| PBGetVol (a 50-byte record, a Str31 name)
	.set R_CREATE, 30		| PBCreate (a 50-byte record)
	.set R_DELETE, 36		| PBDelete (a 50-byte record)
	.set RECORD_SIZE, 42
	.set RECORD_MAGIC, 0x50425231
	.set STAGES, 9

	.set PB_SIZE, 128
	.set IO_RESULT, 16
	.set IO_NAMEPTR, 18
	.set IO_VREFNUM, 22
	.set IO_REFNUM, 24
	.set IO_PERMSSN, 27
	.set IO_FDIRINDEX, 28
	.set IO_BUFFER, 32
	.set IO_REQCOUNT, 36
	.set IO_POSMODE, 44
	.set IO_POSOFFSET, 46
	.set FS_RD_PERM, 1
	.set FS_WR_PERM, 2
	.set FS_FROM_START, 1
	.set DUP_FN_ERR, -48
	.set MAX_INDEX, 200
