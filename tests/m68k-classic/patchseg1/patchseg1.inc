| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the patchseg1 fixture (our own source, GNU as syntax for m68k-elf).
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _Write, 0xA003
	.set _Close, 0xA001
	.set _NewPtr, 0xA11E
	.set _BlockMove, 0xA02E
	.set _GetToolTrapAddress, 0xA746
	.set _SetToolTrapAddress, 0xA647

| Two jump table entries: main (segment 1) and the routine of segment 2
	.set JT_OFFSET, 32
	.set JT_LENGTH, 16
	.set G_RECORD, -16
	.set G_PB, -152
	.set BELOW_A5, 160
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH
| The result record, written big-endian to the file PATCHSEG1.result
	.set R_MAGIC, 0			| 'PSG1'
	.set R_SEG, 4			| long: what the routine of segment 2 returns
	.set R_COUNT, 8			| long: how often the patch got control back
	.set R_AGAIN, 12		| long: what a second call of the routine returns
	.set RECORD_SIZE, 16
	.set RECORD_MAGIC, 0x50534731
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
