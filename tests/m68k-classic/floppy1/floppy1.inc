| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the floppy1 fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of tools/classic-gen
| (Multiversal, MIT).
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4

	.set _Open, 0xA000
	.set _Close, 0xA001
	.set _Read, 0xA002
	.set _Write, 0xA003
	.set _Control, 0xA004
	.set _Status, 0xA005
	.set _MountVol, 0xA00F
	.set _GetVol, 0xA014
	.set _SetVol, 0xA015
	.set _HOpen, 0xA200
	.set _HGetVInfo, 0xA207
	.set _HCreate, 0xA208

	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

	.set BUFFER_SIZE, 1536
	.set RECORD_SIZE, 44
	.set MAX_CALLS, 64
	.set G_PB, -340				| below the 206 bytes of QuickDraw globals under A5
	.set G_VOLUME, G_PB - 4			| word: the default volume at the start
	.set G_TAGS, G_VOLUME - 36
	.set G_LIST, G_TAGS - 40
	.set G_BUFFER, G_LIST - BUFFER_SIZE
	.set G_RECORDS, G_BUFFER - RECORD_SIZE * MAX_CALLS
	.set BELOW_A5, -G_RECORDS
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

	.set LM_UTABLE_BASE, 0x11C
	.set LM_FILE_TAGS, 0x2FC
	.set LM_DRVQHDR, 0x308
	.set SONY_UNIT, 4
	.set SONY_REFNUM, -5

| The result record of one call, big-endian; the file FLOPPY1.result has one for each call of the table in code1.s.
	.set R_RESULT, 0		| word: the result in D0
	.set R_ACTUAL, 2		| long: ioActCount
	.set R_POSITION, 6		| long: ioPosOffset
	.set R_FIRST, 10		| long: the first four bytes of the buffer
	.set R_LAST, 14			| long: the first four bytes of the last block of the request
	.set R_TAGS, 18			| long: the first four bytes of the file tags buffer
	.set R_PARAM, 22		| 22 bytes from csParam, or of what the call gives instead (code1.s)

| The kinds of calls in the table.
	.set K_READ, 0
	.set K_WRITE, 2
	.set K_CONTROL, 4
	.set K_STATUS, 6
	.set K_OPEN, 8
	.set K_CLOSE, 10
	.set K_MOUNT, 12
	.set K_VINFO, 14
	.set K_DIRECT, 16
	.set K_QUEUE, 18
	.set K_SETVOL, 20

	.set PB_SIZE, 128
	.set IO_TRAP, 6
	.set IO_NAMEPTR, 18
	.set IO_VREFNUM, 22
	.set IO_REFNUM, 24
	.set IO_PERMSSN, 27
	.set CS_CODE, 26
	.set CS_PARAM, 28
	.set IO_BUFFER, 32
	.set IO_REQCOUNT, 36
	.set IO_ACTCOUNT, 40
	.set IO_POSMODE, 44
	.set IO_POSOFFSET, 46
	.set IO_VDRVINFO, 66
	.set FS_WR_PERM, 2
	.set FS_FROM_START, 1
	.set DUP_FN_ERR, -48
