| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the run-loop fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of
| tools/classic-gen (Multiversal, MIT); frames follow Inside Macintosh volume I "Using Assembly Language" (I-90, I-91).
	.set _NewHandle, 0xA122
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
	.set _NewCWindow, 0xAA45
	.set _ShowWindow, 0xA915
	.set _DisposeWindow, 0xA914
	.set _SetPort, 0xA873
	.set _FillRect, 0xA8A5
	.set _FrameRect, 0xA8A1
	.set _EraseRect, 0xA8A3
	.set _MoveTo, 0xA893
	.set _LineTo, 0xA891
	.set _DrawString, 0xA884
	.set _SetRect, 0xA8A7
	.set _PostEvent, 0xA02F
	.set _WaitNextEvent, 0xA860
	.set _FlushEvents, 0xA032

	.set LM_CurrentA5, 0x904

| Extra event-loop passes (6 ticks each) after the checks, so a screenshot can be taken of the open window: --defsym HOLD_PASSES=n
	.ifndef HOLD_PASSES
	.set HOLD_PASSES, 0
	.endif

| The jump table: A5 offset of the table (CODE 0 header), 8-byte entries, one per exported routine.
	.set JT_OFFSET, 32
	.set JT_ENTRIES, 2
	.set JT_LENGTH, JT_ENTRIES * 8
	.set JT_SEG2_VALUE, JT_OFFSET + 1 * 8 + 2
	.set JT_FIRST_SEG1, 0 * 8
	.set JT_FIRST_SEG2, 1 * 8
	.set HEADER_SIZE, 4
	.set ENTRY_OFFSET, 0

| The A5 world. Below A5: the QuickDraw globals InitGraf fills (130 bytes, ending with thePort at -4(A5)), then the application's.
	.set G_QD_THEPORT, -4
	.set G_QD_RANDSEED, -130
	.set G_QD_BLACK, -20
	.set G_QD_WHITE, -12
	.set G_RECORD, -176		| the result record, RECORD_SIZE bytes
	.set G_EVENT, -192		| an EventRecord, 16 bytes
	.set G_WINDOW, -196		| long: the window
	.set G_PB, -328			| an HFS parameter block, 128 bytes
	.set BELOW_A5, 336
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The result record, written big-endian to the file RUN2.result.
	.set R_MAGIC, 0			| 'RUN2'
	.set R_FLAGS, 4			| word: bit 0 0(A5) points at thePort, 1 randSeed is 1, 2 the window exists, 3 pixels found
	.set R_PIXSIZE, 6		| word: the window pixel map's pixelSize
	.set R_PIXEL_IN, 8		| long: the pixel at local (5,5), inside the black fill (in the pixel size's width)
	.set R_PIXEL_OUT, 12		| long: the pixel at local (100,100), outside every fill
	.set R_MOUSE, 16		| word: mouse-down events seen
	.set R_KEYMSG, 18		| long: message of the key-down event seen
	.set R_SEG2, 22			| word: segment 2's result
	.set R_WAITS, 24		| word: WaitNextEvent calls made
	.set R_RETURNED, 26		| word: 1 after the last check
	.set RECORD_SIZE, 32
	.set RECORD_MAGIC, 0x52554E32
	.set SEG2_VALUE, 0x5A5A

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
