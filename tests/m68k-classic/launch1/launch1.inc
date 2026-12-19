| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the launch1 fixtures (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of tools/classic-gen
| (Multiversal, MIT); frames follow Inside Macintosh volume I "Using Assembly Language" (I-90, I-91).
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _Launch, 0xA9F2
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _HGetVol, 0xA214
	.set _Write, 0xA003
	.set _Close, 0xA001

| The jump table: A5 offset of the table (CODE 0 header), one 8-byte entry (main, segment 1).
	.set JT_OFFSET, 32
	.set JT_LENGTH, 8
| The A5 world. Below A5: the application's globals.
	.set G_RECORD, -176		| the result record, RECORD_SIZE bytes
	.set G_PB, -304			| an HFS parameter block, 128 bytes
	.set G_SPEC, -380		| an FSSpec, 70 bytes (plus a pad word)
	.set G_BLK, -428		| the extended launch parameter block, 44 bytes (plus a pad)
	.set G_OLD, -440		| the old-form block: a long (the name) and a word
	.set BELOW_A5, 448
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH
| The result record of the launching application, written big-endian to the file LAUNCH1.result.
	.set R_MAGIC, 0			| LNC1
	.set R_ERR1, 4			| word: the result of the extended-block launch with launchContinue
	.set R_PSN, 6			| long: launchProcessSN.low that came back
	.set R_MISSING, 10		| word: the result of an old-form launch of a name that is not there
	.set R_VOL_ERR, 12		| word: the result of PBHGetVol
	.set RECORD_SIZE, 32
	.set RECORD_MAGIC, 0x4C4E4331
	.set PB_SIZE, 128
	.set IO_NAMEPTR, 18
	.set IO_VREFNUM, 22
	.set IO_PERMSSN, 27
	.set IO_BUFFER, 32
	.set IO_REQCOUNT, 36
	.set IO_POSMODE, 44
	.set IO_POSOFFSET, 46
	.set IO_DIRID, 48
	.set FS_WR_PERM, 2
	.set FS_FROM_START, 1
	.set FS_FROM_LEOF, 2
	.set DUP_FN_ERR, -48
	.set EXTENDED_BLOCK, 0x4C43
	.set EXTENDED_LENGTH, 32
	.set LAUNCH_CONTINUE, 0x4000
