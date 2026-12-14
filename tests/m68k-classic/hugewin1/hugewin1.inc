| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the huge window fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of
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
	.set _GetNextEvent, 0xA970
	.set _TickCount, 0xA975
	.set _SetPort, 0xA873
	.set _LocalToGlobal, 0xA870
	.set _GetPortBounds, 0xA87F

| The jump table: one routine in segment 1.
	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

| The A5 world. The QuickDraw globals end with thePort at -4(A5) (Imaging With QuickDraw, Table 2-1): qd.screenBits at -126(A5).
	.set G_QD_THEPORT, -4
	.set G_QD_SCREENBITS, -126
	.set G_RECORD, -192		| the result record, RECORD_SIZE bytes
	.set G_PB, -330			| an HFS parameter block, 128 bytes
	.set G_EVENT, -346		| an EventRecord, 16 bytes
	.set BELOW_A5, 350
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The result record, written big-endian to the file HWN1.result: the step word, then what the program saw of its window
	.set R_MAGIC, 0			| 'HWN1'
	.set R_STEP, 4			| word: 1 once the bar is written and the program waits, 2 at the end
	.set R_WINPTR, 6		| word: 1 when NewWindow gave a window
	.set R_BOUNDS, 8		| the window's portRect, 8 bytes (top, left, bottom, right)
	.set R_PBOUNDS, 16		| the port's portBits.bounds, 8 bytes (minus the global place of its top left corner)
	.set R_SBOUNDS, 24		| the portRect of the small window, 8 bytes
	.set R_SPBOUNDS, 32		| the bounds of the BitMap of its port, 8 bytes
	.set RECORD_SIZE, 40
	.set RECORD_MAGIC, 0x48574E31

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
