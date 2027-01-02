| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the jswap1 fixture (our own source, GNU as syntax for m68k-elf). The trap words and the low-memory addresses are those of Inside
| Macintosh: volume IV (Font Manager: FMSwapFont, FMInput, FMOutput) and the universal interfaces; frames follow Inside Macintosh volume I "Using Assembly Language" (I-90, I-91).
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _Write, 0xA003
	.set _Close, 0xA001
	.set _FMSwapFont, 0xA901
	.set JSwapFont, 0x08E0
	.set JT_OFFSET, 32
	.set JT_LENGTH, 8
	.set G_RECORD, -176		| the result record, RECORD_SIZE bytes
	.set G_PB, -304			| an HFS parameter block, 128 bytes
	.set BELOW_A5, 448
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH
| The result record, written to the file JSWAP1.result: the magic, the long in the JSwapFont vector, the 26 bytes of the FMOutput record the vector's routine
| returned, and the 26 bytes of the FMOutput record the trap returned for the same FMInput request.
	.set R_MAGIC, 0			| JSW1
	.set R_VECTOR, 4		| long: JSwapFont
	.set R_OUT_VEC, 8		| FMOutput through the vector (26 bytes)
	.set R_OUT_TRAP, 34		| FMOutput through the trap (26 bytes)
	.set RECORD_SIZE, 60
	.set RECORD_MAGIC, 0x4A535731
	.set G_INREC, -112		| the FMInput record: family, size, face, needBits, device, numer, denom (14 bytes)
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
