| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the date1 fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of tools/classic-gen
| (Multiversal, MIT); frames follow Inside Macintosh volume I "Using Assembly Language" (I-90, I-91).
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _SecondsToDate, 0xA9C6
	.set _DateToSeconds, 0xA9C7
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _Write, 0xA003
	.set _Close, 0xA001
	.set JT_OFFSET, 32
	.set JT_LENGTH, 8
	.set G_RECORD, -176		| the result record, RECORD_SIZE bytes
	.set G_PB, -304			| an HFS parameter block, 128 bytes
	.set BELOW_A5, 448
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH
| The result record, written big-endian to the file DATE1.result: the DateTimeRec that _SecondsToDate made of 3029529600 (2000-01-01 00:00:00, a
| Saturday: dayOfWeek 7), then the seconds that _DateToSeconds made of that record.
	.set R_MAGIC, 0			| DAT1
	.set R_DATE, 4			| DateTimeRec: year, month, day, hour, minute, second, dayOfWeek (seven words)
	.set R_SECONDS, 18		| long
	.set RECORD_SIZE, 32
	.set RECORD_MAGIC, 0x44415431
	.set TEST_SECONDS, 3029529600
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
