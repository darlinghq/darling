| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the classic screen close fixture cclose1 (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of
| tools/classic-gen (Multiversal, MIT); frames follow Inside Macintosh volume I "Using Assembly Language" (I-90, I-91).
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
	.set _NewWindow, 0xA913
	.set _FrontWindow, 0xA924
	.set _FindWindow, 0xA92C
	.set _SetPort, 0xA873
	.set _PaintRect, 0xA8A2
	.set _EraseRect, 0xA8A3
	.set _LocalToGlobal, 0xA870
	.set _WaitNextEvent, 0xA860
	.set _AEDispatch, 0xA816
	.set AE_PROCESS_APPLE_EVENT, 0x021B
	.set EV_WHAT, 0
	.set EV_MESSAGE, 2
	.set EV_WHERE, 10
	.set HIGH_LEVEL_EVENT, 23
	.set AEVT, 0x61657674		| 'aevt'
	.set QUIT, 0x71756974		| 'quit'

	.ifndef HOLD_PASSES
	.set HOLD_PASSES, 0
	.endif
	.set SETTLE_PASSES, 30		| event-loop passes of 1 tick before the screen is read

	.set LM_MBarHeight, 0xBAA

| The jump table: one routine in segment 1.
	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

| The A5 world. The QuickDraw globals end with thePort at -4(A5); qd.screenBits is at -126(A5) (Imaging With QuickDraw, Table 2-1).
	.set G_QD_THEPORT, -4
	.set G_QD_SCREENBITS, -126
	.set G_RECORD, -240		| the result record, RECORD_SIZE bytes
	.set G_PB, -368			| an HFS parameter block, 128 bytes
	.set G_EVENT, -384		| an EventRecord, 16 bytes
	.set G_PT, -388			| a Point
	.set BELOW_A5, 388
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The result record, written big-endian to the file CCLS1.result, followed by the screen's pixels (screenBits, rowBytes times its height)
	.set R_MAGIC, 0			| 'CSC1'
	.set R_STAGE, 4			| word: the number of the last check that was reached
	.set R_SB, 8			| screenBits: baseAddr (long), rowBytes (word), bounds (4 words): 14 bytes
	.set R_MBAR, 22			| word: MBarHeight
	.set R_A, 24			| long: window A, in front of all the windows, painted black
	.set R_B, 28			| long: window B, made behind all the windows (behind NIL), painted black
	.set R_C, 32			| long: window C, made behind A (in front of B), erased white
	.set R_LIST, 36			| 4 longs: FrontWindow, then each nextWindow, until NIL
	.set R_GLOBAL, 52		| Point: LocalToGlobal of (0, 0) in A
	.set R_ORIGIN, 56		| 2 words: top and left of A's portBits.bounds
	.set R_FIND, 60			| 6 FindWindow results: part (word), window (long)
	.set FIND_COUNT, 6
	.set RECORD_SIZE, 96
	.set RECORD_MAGIC, 0x43534331
	.set WIN_NEXT, 144		| WindowRecord.nextWindow
	.set PORT_BOUNDS, 8		| GrafPort.portBits.bounds
	.set PORT_RECT, 16		| GrafPort.portRect

	.set PB_SIZE, 128
	.set IO_RESULT, 16
	.set IO_NAMEPTR, 18
	.set IO_REFNUM, 24
	.set IO_PERMSSN, 27
	.set IO_BUFFER, 32
	.set IO_REQCOUNT, 36
	.set IO_POSMODE, 44
	.set IO_POSOFFSET, 46
	.set FS_WR_PERM, 2
	.set FS_FROM_START, 1
	.set DUP_FN_ERR, -48
