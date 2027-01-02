| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the rgncl1 fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of tools/classic-gen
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
	.set _InitCursor, 0xA850
	.set _NewWindow, 0xA913
	.set CurStackBase, 0x908
	.set _InitGraf, 0xA86E
	.set _InitFonts, 0xA8FE
	.set _InitWindows, 0xA912
	.set _InitMenus, 0xA930
	.set _NewWindow, 0xA913
	.set _SetPort, 0xA873
	.set _EraseRect, 0xA8A3
	.set _FrameRect, 0xA8A1
	.set _GetResource, 0xA9A0
	.set _OffsetRgn, 0xA8E0
	.set _PtInRgn, 0xA8E8
	.set _SetClip, 0xA879
	.set _PaintRect, 0xA8A2
	.set _FrameRoundRect, 0xA8B0
	.set _NewRgn, 0xA8D8
	.set _OpenRgn, 0xA8DA
	.set _CloseRgn, 0xA8DB
	.set _ClosePicture, 0xA8F4
	.set _DrawPicture, 0xA8F6
	.set _GetPixel, 0xA865
	.set G_RGN, -184		| long: the region handle
	.set G_DEFINED_RGN, -188	| long: the region made by drawing a rounded rectangle

| The jump table: A5 offset of the table (CODE 0 header), one 8-byte entry (main, segment 1).
	.set JT_OFFSET, 32
	.set JT_LENGTH, 8
| The A5 world. Below A5: the QuickDraw globals InitGraf fills (130 bytes, ending with thePort at -4(A5)), then the application's.
	.set G_QD_THEPORT, -4
	.set G_RECORD, -176		| the result record, RECORD_SIZE bytes
	.set G_WINDOW, -180		| long: the window
	.set G_PB, -328			| an HFS parameter block, 128 bytes
	.set BELOW_A5, 338			| not a multiple of 4: A5 minus CurStackBase must still be this
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH
| The result record, written big-endian to the file RGNCL1.result.
	.set R_MAGIC, 0			| 'RGNC'
	.set R_RGN, 4			| long: the region handle GetResource gave
	.set R_IN, 8			| word: PtInRgn of a point inside
	.set R_OUT, 10			| word: PtInRgn of a point outside
	.set R_IN_MOVED, 12		| word: PtInRgn of the moved point inside after OffsetRgn
	.set R_OUT_MOVED, 14		| word: PtInRgn of the old point after OffsetRgn
	.set R_LEFT, 16			| word: the left of the bounds after OffsetRgn (the area starts at 12, the resource's header says 10: the bounds are those of the area)
	.set R_CLIP_IN, 18		| word: GetPixel inside the clip after PaintRect
	.set R_CLIP_OUT, 20		| word: GetPixel outside the clip
	.set R_DEFINED_RGN, 22		| long: the region made by OpenRgn/FrameRoundRect/CloseRgn
	.set R_DEFINED_IN, 26		| word: a central point is in the defined region
	.set R_DEFINED_CORNER, 28	| word: the rounded-off top-left point is outside
	.set R_DEFINED_RIGHT, 30	| word: right edge of the defined region's bounds
	.set RECORD_SIZE, 32
	.set RECORD_MAGIC, 0x52474e43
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
