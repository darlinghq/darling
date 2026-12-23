| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the grow icon clipping fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of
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
	.set _SetPort, 0xA873
	.set _EraseRect, 0xA8A3
	.set _ClipRect, 0xA87B
	.set _GetPixel, 0xA865
	.set _DrawGrowIcon, 0xA904

| The jump table: one routine in segment 1.
	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

| The A5 world.
	.set G_QD_THEPORT, -4
	.set G_RECORD, -192		| the result record, RECORD_SIZE bytes
	.set G_PB, -330			| an HFS parameter block, 128 bytes
	.set BELOW_A5, 350
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| A GrafPort's clipRgn handle (Imaging With QuickDraw, "The GrafPort Record").
	.set PORT_CLIPRGN, 28

| The result record, written big-endian to the file GIC1.result.
	.set R_MAGIC, 0			| 'GIC1'
	.set R_STAGE, 4			| word: 1 once all the tests have run
	.set R_PIXELS, 6		| five bytes, 1 for a black pixel: see code1.s
	.set R_CLIPKEPT, 11		| byte: 1 if the clip region was still the size box after DrawGrowIcon
	.set RECORD_SIZE, 12
	.set RECORD_MAGIC, 0x47494331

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
