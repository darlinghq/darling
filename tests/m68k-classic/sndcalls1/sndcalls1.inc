| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the sndcalls1 fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of tools/classic-gen
| (Multiversal, MIT).
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4

	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _Write, 0xA003
	.set _Close, 0xA001
	.set _SoundDispatch, 0xA800

	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

	.set G_RECORD, -300		| the result record, RECORD_SIZE bytes (below the 206 bytes of QuickDraw globals under A5)
	.set G_PB, -428
	.set G_SPB, -492
	.set SPB_SIZE, 64
	.set G_VOLUME, -496
	.set BELOW_A5, 496
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The result record, big-endian, in the file SNDCALLS1.result.
	.set R_MAGIC, 0			| 'SCL1'
	.set R_NOBLOCK, 4
	.set R_NODEVICE, 8
	.set R_SNDRECORD, 12
	.set R_OUTPUT1, 16
	.set R_OUTPUT2, 20
	.set R_BEEP1, 24
	.set R_BEEP2, 28
	.set R_MOVED, 32
	.set RECORD_SIZE, 36
	.set RECORD_MAGIC, 0x53434C31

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
