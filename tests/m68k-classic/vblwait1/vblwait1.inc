| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the vblwait1 fixture (our own source, GNU as syntax for m68k-elf). Trap words: Inside Macintosh volume II (Vertical Retrace Manager,
| File Manager) and volume I (Toolbox Utilities: FixRatio); frames follow Inside Macintosh volume I "Using Assembly Language" (I-90, I-91).
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _Write, 0xA003
	.set _Close, 0xA001
	.set _VInstall, 0xA033
	.set _VRemove, 0xA034
	.set _TickCount, 0xA975
	.set _FixRatio, 0xA869
	.set V_TYPE, 1
| the runs of the task that the application waits for, and how many times it goes round its loop before it gives up
	.set RUNS_WANTED, 30
	.set SPIN_LIMIT, 0x10000000

| The jump table: A5 offset of the table (CODE 0 header), one 8-byte entry (main, segment 1).
	.set JT_OFFSET, 32
	.set JT_LENGTH, 8
| The A5 world. Below A5: room for the QuickDraw globals (130 bytes, ending with thePort at -4(A5)), then the application's.
	.set G_RECORD, -176		| the result record, RECORD_SIZE bytes
	.set G_PB, -328			| an HFS parameter block, 128 bytes
	.set G_TASK, -348		| 18 bytes: the VBL task (VBLTask, 14 bytes) and the application's A5 after it
	.set G_COUNT, -350		| word: the runs of the task's routine
	.set BELOW_A5, 360
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH
| The VBL task (Inside Macintosh volume II, "The Vertical Retrace Manager": VBLTask)
	.set VBL_ADDR, 6
	.set VBL_COUNT, 10
	.set VBL_PHASE, 12
	.set VBL_A5, 14
| The result record, written big-endian to the file VBW1.result.
	.set R_MAGIC, 0			| 'VBW1'
	.set R_ERR1, 4			| word: _VInstall's result (0)
	.set R_ERR2, 6			| word: _VRemove's result (0)
	.set R_RUNS, 8			| word: the runs of the routine when the loop ended (RUNS_WANTED or more)
	.set R_LEFT, 12			| long: what was left of SPIN_LIMIT when the loop ended (0: it gave up)
	.set R_TICKS, 16		| long: the ticks the loop took (about RUNS_WANTED)
	.set R_RATIO, 20		| long: what FixRatio(1, 2) gave the routine the last time (0x00008000)
	.set RECORD_SIZE, 32
	.set RECORD_MAGIC, 0x56425731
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
