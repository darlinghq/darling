| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the TextEdit alignment fixture tejust1 (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of tools/classic-gen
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
	.set _OpenPort, 0xA86F
	.set _TENew, 0xA9D2
	.set _TESetText, 0xA9CF
	.set _TESetSelect, 0xA9D1
	.set _TECalText, 0xA9D0
	.set _TESetJust, 0xA9DF
	.set _TEUpdate, 0xA9D3
	.set _PaintRect, 0xA8A2
	.set _GetPixel, 0xA865
	.set PIXEL_H, 190
	.set PIXEL_V, 50

| The jump table: one routine in segment 1.
	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

| The A5 world. The QuickDraw globals end with thePort at -4(A5) and begin at -130.
	.set G_QD_THEPORT, -4
	.set G_PB, -300			| an HFS parameter block, 128 bytes
	.set G_RECORD, -440		| the result record, RECORD_SIZE bytes
	.set G_PORT, -600		| the GrafPort of OpenPort, 108 bytes
	.set BELOW_A5, 700
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH


| The result record, written big-endian to the file TEJUST1.result.
	.set R_MAGIC, 0			| 'TEJ1'
	.set R_STAGE, 4			| word: the number of the last call that returned
	.set R_PIXEL, 6			| word: 1 when the pixel is still black after TESetJust
	.set RECORD_SIZE, 8
	.set RECORD_MAGIC, 0x54454A31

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
