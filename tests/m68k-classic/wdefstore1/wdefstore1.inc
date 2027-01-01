| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the stored window definition fixture wdefstore1 (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones
| of tools/classic-gen (Multiversal, MIT); frames follow Inside Macintosh volume I "Using Assembly Language" (I-90, I-91).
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
	.set _FindWindow, 0xA92C
	.set _GetResource, 0xA9A0
	.set _GetNextEvent, 0xA970
	.set _RectRgn, 0xA8DF
	.set _FrameRect, 0xA8A1

| The jump table: one routine in segment 1.
	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

| The window record (Inside Macintosh: Macintosh Toolbox Essentials, "The Window Record"), a GrafPort first
	.set W_BITS_TOP, 8		| portBits.bounds.topLeft
	.set W_BITS_LEFT, 10
	.set W_PORT_RECT, 16
	.set W_STRUC_RGN, 114
	.set W_CONT_RGN, 118
	.set W_DEF_PROC, 126
	.set W_REF_CON, 152
	.set WINDOW_RECORD, 156
	.set RGN_BBOX, 2		| rgnSize, then rgnBBox (top, left, bottom, right)

| The window definition function's messages and hit codes, and FindWindow's (Inside Macintosh volume I, Window Manager)
	.set wDraw, 0
	.set wHit, 1
	.set wCalcRgns, 2
	.set wDispose, 4
	.set wNoHit, 0
	.set wInContent, 1
	.set wInDrag, 2

| What the definition of the program reaches through the window's refCon
	.set C_DRAWS, 0			| words: how often it got wDraw and wDispose
	.set C_DISPOSES, 2
	.set COUNTS_SIZE, 4

| The frame of the program's definition around the content
	.set TOP_BAND, 5
	.set SIDE_BAND, 3

| The A5 world. The QuickDraw globals end with thePort at -4(A5).
	.set G_QD_THEPORT, -4
	.set G_PB, -300			| an HFS parameter block, 128 bytes
	.set G_RECORD, -340		| the result record, RECORD_SIZE bytes
	.set G_SAVED_DEF, -344		| windowDefProc of A as it was made
	.set G_EVENT, -360		| an event record (16 bytes)
	.set G_WINDOW_A, -520		| the storage of window A (156 bytes)
	.set G_WINDOW_C, -524		| window C (no storage of the program's)
	.set G_OWN_DEF, -528		| the handle of 'WDEF' 128
	.set G_FOUND, -532		| FindWindow's window
	.set G_COUNTS, -540
	.set BELOW_A5, 560
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The result record, written big-endian to the file WDSTORE1.result
	.set R_MAGIC, 0			| 'WDT1'
	.set R_STAGE, 4			| word: 5 at the end
	.set R_GAP_A, 6			| word: content top less structure top of window A, a document window
	.set R_TOP_OWN, 8		| word: the same after the program stored 'WDEF' 128 in A's windowDefProc
	.set R_LEFT_OWN, 10		| word: content left less structure left then
	.set R_HIT, 12			| word: FindWindow's part for a point in the band above A's content then
	.set R_DRAWS, 14		| word: wDraw messages by then
	.set R_GAP_BACK, 16		| word: A with its own windowDefProc stored back
	.set R_TOP_C, 18		| word: window C, made without storage, after the same store
	.set R_DISPOSES, 20		| word: wDispose messages after DisposeWindow of C
	.set RECORD_SIZE, 24
	.set RECORD_MAGIC, 0x57445431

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
