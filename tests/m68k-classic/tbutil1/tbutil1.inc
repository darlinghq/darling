| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the tbutil1 fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of tools/classic-gen
| (Multiversal, MIT); frames follow Inside Macintosh volume I "Using Assembly Language" (I-90, I-91).
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _DeltaPoint, 0xA94F
	.set _SlopeFromAngle, 0xA8BC
	.set _AngleFromSlope, 0xA8C4
	.set _LongMul, 0xA867
	.set _Microseconds, 0xA193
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
| The result record, written big-endian to the file TBUTIL1.result: what the Toolbox Utilities of QuickDraw and the Time Manager answered.
	.set R_MAGIC, 0			| TBU1
	.set R_DELTA, 4			| long: DeltaPoint((v 10, h 20), (v 3, h 4)): the vertical difference in the high word, the horizontal one in the low word
	.set R_SLOPE, 8			| long: SlopeFromAngle(45)
	.set R_ANGLE, 12		| word: AngleFromSlope(-65536)
	.set R_LMHI, 16			| long: LongMul(100000, -100000): the high long of the 64-bit product
	.set R_LMLO, 20			| long: the low long
	.set R_MICRO_HI, 24		| long: _Microseconds: the high long (A0)
	.set R_MICRO_LO, 28		| long: the low long (D0)
	.set RECORD_SIZE, 32
	.set RECORD_MAGIC, 0x54425531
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
