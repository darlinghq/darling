| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the windowed screen size fixture winsize1 (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of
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
	.set _GetMainDevice, 0xAA2A
	.set _NewWindow, 0xA913
	.set _SetPort, 0xA873
	.set _LocalToGlobal, 0xA870
	.set _WaitNextEvent, 0xA860

	.ifndef HOLD_PASSES
	.set HOLD_PASSES, 0
	.endif
	.set SETTLE_PASSES, 30		| event-loop passes of 1 tick before the windows are read

| low-memory globals: ScreenRow (word) and ScrnBase (long)
	.set LM_ScreenRow, 0x106
	.set LM_ScrnBase, 0x824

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
	.set G_GD, -392			| long: the main device
	.set G_RECT, -400		| the window's rectangle, 8 bytes
	.set G_WIN, -404		| long: the window
	.set BELOW_A5, 404
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The result record, written big-endian to the file WSZ1.result
	.set R_MAGIC, 0			| 'WSZ1'
	.set R_STAGE, 4			| word: the number of the last check that was reached
	.set R_SB, 8			| screenBits: baseAddr (long), rowBytes (word), bounds (4 words): 14 bytes
	.set R_ROW, 22			| word: ScreenRow
	.set R_BASE, 24			| long: ScrnBase
	.set R_GDRECT, 28		| the main device's gdRect: 4 words
	.set R_PMROW, 36		| word: the device's pixel map's rowBytes
	.set R_PMBASE, 38		| long: the device's pixel map's baseAddr
	.set R_PMBOUNDS, 42		| the device's pixel map's bounds: 4 words
	.set R_WINRECT, 50		| the window's rectangle as made (4 words), relative to the screen's bounds
	.set R_WINGLOBAL, 58		| Point: LocalToGlobal of (0, 0) in the window
	.set RECORD_SIZE, 64
	.set RECORD_MAGIC, 0x57535A31
	.set GD_PMAP, 22		| GDevice.gdPMap
	.set GD_RECT, 34		| GDevice.gdRect

	.set PB_SIZE, 128
	.set IO_RESULT, 16
	.set IO_NAMEPTR, 18
	.set IO_PERMSSN, 27
	.set IO_BUFFER, 32
	.set IO_REQCOUNT, 36
	.set IO_POSMODE, 44
	.set IO_POSOFFSET, 46
	.set FS_WR_PERM, 2
	.set FS_FROM_START, 1
	.set DUP_FN_ERR, -48
