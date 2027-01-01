| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the window composition fixture wincompose1 (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of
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
	.set _DisposeWindow, 0xA914
	.set _SetPort, 0xA873
	.set _PaintRect, 0xA8A2
	.set _EraseRect, 0xA8A3
	.set _GetPixel, 0xA865
	.set _GetNextEvent, 0xA970
	.set _BeginUpdate, 0xA922
	.set _EndUpdate, 0xA923

| The jump table: one routine in segment 1.
	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

| The A5 world. The QuickDraw globals end with thePort at -4(A5): qd.screenBits at -126(A5).
	.set G_QD_THEPORT, -4
	.set G_SB_BASE, -126		| qd.screenBits: baseAddr, rowBytes, bounds
	.set G_SB_ROWBYTES, -122
	.set G_PB, -300			| an HFS parameter block, 128 bytes
	.set G_RECORD, -360		| the result record, RECORD_SIZE bytes
	.set G_FIRST, -364		| the first window
	.set G_SECOND, -368		| the second window
	.set G_EVENT, -384		| an event record (16 bytes)
	.set BELOW_A5, 400
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The result record, written big-endian to the file WINCOMP1.result. Each "long" is the 4 bytes of the screen's memory at a place.
	.set R_MAGIC, 0			| 'WCP1'
	.set R_STAGE, 4			| word: 7 at the end
	.set R_ROWBYTES, 6		| word: qd.screenBits.rowBytes
	.set R_PAINTED, 8		| long: at 96, 80 after the first window was painted (black)
	.set R_ERASED, 12		| long: there after it was erased (white)
	.set R_REWRITE, 16		| word: GetPixel at that place after a write of the same black value that was there before
	.set R_FRONT, 18		| long: at 128, 110 after the second window, in front, was painted
	.set R_UNCOVERED, 22		| long: there after the second window went away (the first window's white)
	.set R_UPDATE, 26		| word: 1 when the first window got an update event for what the second one uncovered
	.set RECORD_SIZE, 28
	.set RECORD_MAGIC, 0x57435031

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
