| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the osflags1 fixture (our own source, GNU as syntax for m68k-elf). The trap words are those of Inside Macintosh: Memory and of the
| universal interfaces; frames follow Inside Macintosh volume I "Using Assembly Language" (I-90, I-91).
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _Write, 0xA003
	.set _Close, 0xA001
	.set _PurgeSpace_A, 0xA162	| bit 8 set: the caller gets A0 (the contiguous size) back
	.set _PurgeSpace_D, 0xA062	| bit 8 clear: the dispatcher gives the caller's A0 back
	.set _PurgeSpaceSys, 0xA562	| the Sys flag (bit 10) with bit 8 set
	.set _MaxBlock_D, 0xA061
	.set _MaxBlock_A, 0xA161
	.set _FreeMem_D, 0xA01C
	.set _FreeMem_A, 0xA11C
	.set _MaxMem_A, 0xA11D		| the grow amount comes back in A0
	.set _MaxMem_D, 0xA01D
	.set JT_OFFSET, 32
	.set JT_LENGTH, 8
	.set G_RECORD, -176		| the result record, RECORD_SIZE bytes
	.set G_PB, -304			| an HFS parameter block, 128 bytes
	.set BELOW_A5, 448
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH
| The result record, written big-endian to the file OSFLAGS1.result: 16 longs.
	.set R_MAGIC, 0			| OSF1
	.set R_TOTAL_A, 4		| PurgeSpace 0xA162: total (D0)
	.set R_CONTIG_A, 8		| PurgeSpace 0xA162: contiguous (A0)
	.set R_TOTAL_D, 12		| PurgeSpace 0xA062: total (D0)
	.set R_KEPT_D, 16		| PurgeSpace 0xA062: A0 afterwards (the dispatcher restores the caller's)
	.set R_MAXBLOCK_D, 20		| MaxBlock 0xA061
	.set R_MAXBLOCK_A, 24		| MaxBlock 0xA161
	.set R_FREE_D, 28		| FreeMem 0xA01C
	.set R_FREE_A, 32		| FreeMem 0xA11C
	.set R_MAXMEM_A, 36		| MaxMem 0xA11D: D0
	.set R_GROW_A, 40		| MaxMem 0xA11D: A0 (the grow amount)
	.set R_MAXMEM_D, 44		| MaxMem 0xA01D: D0
	.set R_KEPT_MAXMEM_D, 48	| MaxMem 0xA01D: A0 afterwards
	.set R_SYS_TOTAL, 52		| PurgeSpaceSys 0xA562: total (D0)
	.set R_SYS_CONTIG, 56		| PurgeSpaceSys 0xA562: contiguous (A0)
	.set R_RESERVED, 60
	.set RECORD_SIZE, 64
	.set RECORD_MAGIC, 0x4F534631
	.set SENTINEL, 0x5A5A5A5A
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
