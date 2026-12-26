| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the slotint1 fixture (our own source, GNU as syntax for m68k-elf). Trap words: Inside Macintosh volume V (Start Manager) and
| Inside Macintosh: Devices (Slot Manager); frames follow Inside Macintosh volume I "Using Assembly Language" (I-90, I-91).
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _Write, 0xA003
	.set _Close, 0xA001
	.set _GetVideoDefault, 0xA080
	.set _SetVideoDefault, 0xA081
	.set _SIntInstall, 0xA075
	.set _SIntRemove, 0xA076
	.set SLOT, 0x0B
	.set SIQ_TYPE, 6
	.set _TickCount, 0xA975

| The jump table: A5 offset of the table (CODE 0 header), one 8-byte entry (main, segment 1).
	.set JT_OFFSET, 32
	.set JT_LENGTH, 8
| The A5 world. Below A5: room for the QuickDraw globals (130 bytes, ending with thePort at -4(A5)), then the application's.
	.set G_RECORD, -176		| the result record, RECORD_SIZE bytes
	.set G_PB, -328			| an HFS parameter block, 128 bytes
	.set G_ELEM, -344		| 16 bytes: the slot interrupt queue element (SQElem)
	.set G_COUNT, -346		| word: the runs of the routine
	.set G_A1, -350			| long: A1 as the routine saw it
	.set G_VIDEO, -352		| 2 bytes: a DefVideoRec (sdSlot, sdsResource)
	.set BELOW_A5, 360
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH
| The result record, written big-endian to the file SIN1.result.
	.set R_MAGIC, 0			| 'SIN1'
	.set R_VIDEO1, 4		| 2 bytes: the DefVideoRec of the first _GetVideoDefault (no default: sdSlot 0)
	.set R_VIDEO2, 6		| 2 bytes: the DefVideoRec after _SetVideoDefault of slot SLOT, sResource 0x80
	.set R_ERR1, 8			| word: _SIntInstall's result (0)
	.set R_RUNS, 10			| word: the runs of the routine in about 30 ticks (one per vertical retrace)
	.set R_A1, 12			| long: A1 as the routine saw it (sqParm)
	.set R_PARM, 16			| long: sqParm (the program's A5)
	.set R_ERR2, 20			| word: _SIntRemove's result (0)
	.set R_RUNS2, 22		| word: the runs counted in the 30 ticks after _SIntRemove (0)
	.set RECORD_SIZE, 32
	.set RECORD_MAGIC, 0x53494E31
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
