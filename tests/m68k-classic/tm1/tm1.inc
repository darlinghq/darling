| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the tm1 fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of tools/classic-gen
| (Multiversal, MIT: TimeMgr.yaml InsTime 0xA058, RmvTime 0xA059, PrimeTime 0xA05A; OSUtil VInstall 0xA033, VRemove 0xA034; ToolboxEvent TickCount 0xA975); frames
| follow Inside Macintosh volume I "Using Assembly Language" (I-90, I-91); the TMTask offsets are Inside Macintosh: Processes 3-55 to 3-73 (qType 4, tmAddr 6, tmCount 10,
| 22 bytes with tmWakeUp and tmReserved); the VBL task offsets are vbl1's (qType 4, vblAddr 6, vblCount 10).
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _Write, 0xA003
	.set _Close, 0xA001
	.set _VInstall, 0xA033
	.set _VRemove, 0xA034
	.set _TickCount, 0xA975
	.set CurrentA5, 0x904
	.set _InsTime, 0xA058
	.set _RmvTime, 0xA059
	.set _PrimeTime, 0xA05A
| The jump table: A5 offset of the table (CODE 0 header), one 8-byte entry (main, segment 1).
	.set JT_OFFSET, 32
	.set JT_LENGTH, 8
| The A5 world. G_PB and G_RECORD are as in vbl1; the tasks and counters are below them.
	.set G_RECORD, -176		| the result record, RECORD_SIZE bytes
	.set G_PB, -328			| an HFS parameter block, 128 bytes
	.set G_T1, -400			| 22 bytes each: the TMTasks (task 1 runs and primes itself; 2 is removed; 3 has no routine; 4 runs behind a masked SR)
	.set G_T2, -424
	.set G_T3, -448
	.set G_T4, -472
	.set G_VBLT, -488		| 14 bytes: a VBL task that runs while task 1 does
	.set G_C1, -490			| word: runs of task 1
	.set G_A1, -494			| long: A1 as task 1 saw it
	.set G_C2, -496			| word: runs of task 2
	.set G_C4, -498			| word: runs of task 4
	.set G_VIOL, -500		| word: runs of the VBL task while task 1's routine was inside PrimeTime
	.set G_VRUNS, -502		| word: runs of the VBL task
	.set G_IN, -504			| word: 1 while task 1's routine is inside PrimeTime
	.set ZERO_FROM, -512
	.set ZERO_LONGS, 34		| clears -512 up to -376
	.set BELOW_A5, 512
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH
| The result record, written big-endian to the file TM1.result.
	.set R_MAGIC, 0			| 'TM1 '
	.set R_RUNS, 4			| word: runs of task 1 (it primes itself 5 times with 20 ms: 6)
	.set R_QTYPE1, 6		| word: qType of task 1 after its last run (bit 15 clear)
	.set R_A1, 8			| long: A1 as task 1 saw it
	.set R_TASK, 12			| long: the address of task 1
	.set R_COUNT2, 16		| long: tmCount of task 2 after RmvTime of 500 ms (negative: the remaining time)
	.set R_RUNS2, 20		| word: runs of task 2 after 60 ticks (0)
	.set R_QTYPE3, 22		| word: qType of task 3 (no routine) after it expired (bit 15 clear)
	.set R_MASKED, 24		| word: runs of task 4 while the SR masks interrupts (0)
	.set R_UNMASKED, 26		| word: runs of task 4 after the mask is cleared (1)
	.set R_VIOL, 28			| word: VBL runs inside task 1's PrimeTime (0)
	.set R_VRUNS, 30		| word: VBL runs while task 1 ran (more than 0)
	.set R_TICKS4, 32		| word: the ticks that passed while task 4's 5 ms were spent behind the mask (at least 2)
	.set RECORD_SIZE, 36
	.set RECORD_MAGIC, 0x544D3120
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
