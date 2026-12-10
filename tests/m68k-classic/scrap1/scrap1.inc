| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the Scrap Manager fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of
| tools/classic-gen (Multiversal, MIT); frames follow Inside Macintosh volume I "Using Assembly Language" (I-90, I-91).
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _Write, 0xA003
	.set _Close, 0xA001
	.set _NewHandle, 0xA122
	.set _InfoScrap, 0xA9F9
	.set _UnloadScrap, 0xA9FA
	.set _LoadScrap, 0xA9FB
	.set _ZeroScrap, 0xA9FC
	.set _GetScrap, 0xA9FD
	.set _PutScrap, 0xA9FE

| The jump table: one routine in segment 1.
	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

| The A5 world.
	.set G_RECORD, -96		| the result record, RECORD_SIZE bytes
	.set G_PB, -224			| an HFS parameter block, 128 bytes
	.set G_OFF, -228		| a LONGINT for GetScrap's offset
	.set G_HAND, -232		| the handle for GetScrap
	.set BELOW_A5, 232
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The result record, written big-endian to the file SCP1.result.
	.set R_MAGIC, 0			| 'SCP1'
	.set R_PRE_LEN, 4		| long: GetScrap('TEXT') before anything: the length, or the error
	.set R_PRE_DATA, 8		| long: the first four bytes it copied (0 when nothing)
	.set R_INFO_SIZE, 12		| long: scrapSize of InfoScrap at the start
	.set R_ZERO, 16			| long: ZeroScrap's result
	.set R_ZERO_COUNT, 20		| word: scrapCount after ZeroScrap minus before (the change)
	.set R_ZERO_SIZE, 22		| word: scrapSize (low word) after ZeroScrap
	.set R_PUT1, 24			| long: PutScrap('TEXT', 11 bytes)
	.set R_PUT2, 28			| long: PutScrap('DATA', 4 bytes)
	.set R_INFO_AFTER, 32		| long: scrapSize after the two puts
	.set R_GET_LEN, 36		| long: GetScrap(h, 'TEXT', &off): the length
	.set R_GET_DATA, 40		| long: the first four bytes of the handle after it
	.set R_GET_SIZE, 44		| long: GetHandleSize-by-record: the last four bytes of the 11 (offset 7)
	.set R_GET_OFF, 48		| long: the offset
	.set R_GET_NIL, 52		| long: GetScrap(NIL, 'TEXT', &off): the length
	.set R_GET_NONE, 56		| long: GetScrap(NIL, 'PICT', &off): the error
	.set R_LOAD, 60			| long: LoadScrap, UnloadScrap results added (both 0)
	.set R_STATE, 64		| word: scrapState after LoadScrap
	.set RECORD_SIZE, 68
	.set RECORD_MAGIC, 0x53435031

	.set PB_SIZE, 128
	.set IO_RESULT, 16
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
