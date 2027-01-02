| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the romver1 fixture (our own source, GNU as syntax for m68k-elf). The trap words and the low-memory addresses are those of Inside
| Macintosh: Operating System Utilities (Gestalt Manager), volume V (Compatibility Guidelines: ROM85, the ROM version at ROMBase + 8) and the universal interfaces; frames follow Inside Macintosh volume I "Using Assembly Language" (I-90, I-91).
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _Write, 0xA003
	.set _Close, 0xA001
	.set _Gestalt, 0xA1AD
	.set ROM85, 0x028E
	.set ROMBase, 0x02AE
	.set JT_OFFSET, 32
	.set JT_LENGTH, 8
	.set G_RECORD, -176		| the result record, RECORD_SIZE bytes
	.set G_PB, -304			| an HFS parameter block, 128 bytes
	.set BELOW_A5, 448
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH
| The result record, written to the file ROMVER1.result: the magic, the ROM85 word, the ROM version word at ROMBase + 8, the Gestalt 'romv' answer
| (low word), and Gestalt 'mach'.
	.set R_MAGIC, 0			| RMV1
	.set R_ROM85, 4			| word: ROM85
	.set R_ROMVERS, 6		| word: the word at ROMBase + 8
	.set R_ROMV, 8			| word: the low word of Gestalt 'romv'
	.set R_MACH, 10			| word: Gestalt 'mach'
	.set RECORD_SIZE, 12
	.set RECORD_MAGIC, 0x524D5631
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
