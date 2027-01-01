| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the window port fixture screenbits1 (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of tools/classic-gen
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
	.set _NewWindow, 0xA913
	.set _SetPort, 0xA873
	.set _EraseRect, 0xA8A3
	.set _PaintRect, 0xA8A2
	.set _GetPixel, 0xA865
	.set _GetNextEvent, 0xA970
	.set _HideWindow, 0xA916
	.set _ShowWindow, 0xA915
	.set _GetWMgrPort, 0xA910

| The jump table: one routine in segment 1.
	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

| The A5 world. The QuickDraw globals end with thePort at -4(A5) and begin at -130.
	.set G_QD_THEPORT, -4
	.set G_RECORD, -170		| the result record, RECORD_SIZE bytes (the QuickDraw globals fill -130 to -4)
	.set G_PB, -300			| an HFS parameter block, 128 bytes
	.set BELOW_A5, 340
	.set G_WIN, -320		| the window
	.set G_WMGR, -324		| the Window Manager's port
	.set G_EVENT, -316		| an EventRecord, 16 bytes
	.set G_SB_BASE, -126		| qd.screenBits: baseAddr, rowBytes, bounds (the QuickDraw globals end with thePort at -4(A5))
	.set G_SB_ROWBYTES, -122
	.set G_SB_BOUNDS, -120
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The result record, written big-endian to the file SCREENBITS1.result.
	.set R_MAGIC, 0			| 'SBT1'
	.set R_STAGE, 4			| word: the number of the last check that was reached
	.set R_BASE, 8			| long: qd.screenBits.baseAddr
	.set R_ROWBYTES, 12		| word: qd.screenBits.rowBytes
	.set R_BOUNDS, 14		| 4 words: qd.screenBits.bounds
	.set R_WIN_BEFORE, 22		| word: GetPixel at the local point of the window that shows the global point (100, 100), after the program set that pixel in the screen's memory and went through the event loop (0x0100)
	.set R_BLOCK_AFTER, 24		| word: the bit at the global point (100, 100) in the screen's memory after the window was hidden and shown (0x0100)
	.set R_DESK_AFTER, 26		| word: the bit at the global point (10, 300), on the desk, which the program set in the screen's memory, after the same (0x0100)
	.set R_WIN_AFTER, 28		| word: GetPixel at the window's local point after the same (0x0100)
	.set R_WIN_AGAIN, 30		| word: GetPixel at the window's local point (70, 40) after the program set that pixel later, when all the above was done (0x0100)
	.set R_DRAWN_BEFORE, 32		| word: GetPixel in the window where the program painted through the Window Manager's port (0x0100)
	.set R_DRAWN_BLOCK, 34		| word: the bit there in the screen's memory after the window was hidden and shown again (0x0100)
	.set R_DRAWN_AFTER, 36		| word: GetPixel there in the window after the same (0x0100)
	.set RECORD_SIZE, 40
	.set RECORD_MAGIC, 0x53425431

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
