| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the screen row fixture scrrow1 (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of tools/classic-gen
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
	.set _GetMainDevice, 0xAA2A
	.set _PaletteDispatch, 0xAAA2
	.set SEL_SETDEPTH, 0x0A13

| low-memory globals: ScreenRow (word) and ScrnBase (long)
	.set LM_ScreenRow, 0x106
	.set LM_ScrnBase, 0x824

| The jump table: one routine in segment 1.
	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

| The A5 world. The QuickDraw globals end with thePort at -4(A5).
	.set G_QD_THEPORT, -4
	.set G_PB, -300			| an HFS parameter block, 128 bytes
	.set G_RECORD, -360		| the result record, RECORD_SIZE bytes
	.set G_GD, -364			| long: the main device
	.set BELOW_A5, 380
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The result record, written big-endian to the file SCRROW1.result. Each phase has: SetDepth's result, ScreenRow, ScrnBase, then the main device's pixel
| map's rowBytes and baseAddr (12 bytes written by the program in order: word, word, long, word, long, 2 bytes pad).
	.set R_MAGIC, 0			| 'SCR1'
	.set R_STAGE, 4			| word: the last step reached
	.set R_PHASE4, 8		| the phase after SetDepth(4)
	.set R_PHASE8, 24		| the phase after SetDepth(8)
	.set R_ERR, 0
	.set R_ROW, 2
	.set R_BASE, 4
	.set R_PMROW, 8
	.set R_PMBASE, 10
	.set RECORD_SIZE, 40
	.set RECORD_MAGIC, 0x53435231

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
