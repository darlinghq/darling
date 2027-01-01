| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the vblremove1 fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of tools/classic-gen
| (Multiversal, MIT); frames follow Inside Macintosh volume I "Using Assembly Language" (I-90, I-91).
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _Write, 0xA003
	.set _Close, 0xA001
	.set _InitGraf, 0xA86E
	.set _InitFonts, 0xA8FE
	.set _InitWindows, 0xA912
	.set _InitMenus, 0xA930
	.set _TEInit, 0xA9CC
	.set _InitDialogs, 0xA97B
	.set _InitCursor, 0xA850
	.set _NewWindow, 0xA913
	.set _VInstall, 0xA033
	.set _VRemove, 0xA034
	.set _TickCount, 0xA975
	.set CurrentA5, 0x904
	.set VBLQueue, 0x160		| QHdr: flags word, head, tail (Inside Macintosh: Processes)

| The jump table: A5 offset of the table (CODE 0 header), one 8-byte entry (main, segment 1).
	.set JT_OFFSET, 32
	.set JT_LENGTH, 8
| The A5 world. Below A5: the QuickDraw globals InitGraf fills (130 bytes, ending with thePort at -4(A5)), then the application's.
	.set G_QD_THEPORT, -4
	.set G_RECORD, -176		| the result record, RECORD_SIZE bytes
	.set G_WINDOW, -180		| long: the window
	.set G_PB, -328			| an HFS parameter block, 128 bytes
	.set BELOW_A5, 336
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH
| The result record, written big-endian to the file VBR1.result.
	.set R_MAGIC, 0			| 'VBR1'
	.set R_LOOPS, 4			| word: how many times the task was installed and removed in about 120 ticks
	.set R_ZERO, 6			| word: how many of the removed tasks had a vblCount of 0 (0: the task is counted down to 0 and run in one interrupt)
	.set R_RUNS, 8			| word: the runs of the task in that time
	.set R_AGAIN, 10		| word: the runs in about 30 ticks after a last VInstall, the count left as VRemove left it
	.set R_ERR, 12			| word: the results of VInstall and VRemove, or-ed (0)
	.set R_QUEUE, 14		| word: what was wrong with the queue in low memory (0)
	.set G_TASK, -380		| 14 bytes: the VBL task
	.set G_COUNT, -366		| word: the task's runs, kept in the program's globals
	.set G_A0, -384		| long: A0 of the task's last run
	.set G_PASSED, -388		| long: the address the program passes for the task
	.set G_TASK2, -404		| 14 bytes: a second task, which never runs
	.set BELOW_A5, 468
	.set RECORD_SIZE, 16
	.set RECORD_MAGIC, 0x56425231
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
