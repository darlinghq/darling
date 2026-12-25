| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the busy drawing fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of
| tools/classic-gen (Multiversal, MIT); the low-memory global Ticks is that of Inside Macintosh volume I (I-260); frames follow Inside
| Macintosh volume I "Using Assembly Language" (I-90, I-91).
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
	.set _SetPort, 0xA873
	.set _EraseRect, 0xA8A3
	.set _PaintRect, 0xA8A2
	.set _SectRect, 0xA8AA
	.set _GetNextEvent, 0xA970
	.set _TickCount, 0xA975
	.set Ticks, 0x016A

| The jump table: one routine in segment 1.
	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

| The A5 world. The QuickDraw globals end with thePort at -4(A5) (Imaging With QuickDraw, Table 2-1).
	.set G_QD_THEPORT, -4
	.set G_RECORD, -192		| the result record, RECORD_SIZE bytes
	.set G_RECT, -208		| a rectangle, 8 bytes
	.set G_RECT2, -216		| the rectangle SectRect writes, 8 bytes
	.set G_OLDLEFT, -218		| word: the left edge of the bar on the screen, -1 before the first
	.set G_PB, -346			| an HFS parameter block, 128 bytes
	.set G_EVENT, -362		| an EventRecord, 16 bytes
	.set BELOW_A5, 366
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The result record, written big-endian to the file BSY1.result
	.set R_MAGIC, 0			| 'BSY1'
	.set R_STEP, 4			| word: 1 once the program draws its frames, 2 at the end
	.set R_WINPTR, 6		| word: 1 when NewWindow gave a window
	.set R_DRAWS, 8			| long: the number of bars drawn
	.set RECORD_SIZE, 12
	.set RECORD_MAGIC, 0x42535931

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
