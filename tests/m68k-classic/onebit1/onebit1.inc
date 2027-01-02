| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the one-bit colors fixture onebit1 (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of
| tools/classic-gen (Multiversal, MIT).
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _Write, 0xA003
	.set _Close, 0xA001
	.set _InitGraf, 0xA86E
	.set _CopyBits, 0xA8EC
	.set _OpenPort, 0xA86F
	.set _NewPtr, 0xA11E
	.set _ForeColor, 0xA862
	.set _BackColor, 0xA863
	.set _RGBForeColor, 0xAA14
	.set _RGBBackColor, 0xAA15
	.set JT_OFFSET, 32
	.set JT_LENGTH, 8
	.set ENTRY_OFFSET, 0
	.set G_QD_THEPORT, -4
	.set G_RECORD, -252		| the result record, RECORD_SIZE bytes (below the 206 bytes of QuickDraw globals under A5)
	.set G_SRC1, -260		| the source rows: all ones (black), two bytes
	.set G_SRC0, -264		| all zeros (white)
	.set G_DEST, -268		| the destination row, two bytes
	.set G_SRC1_BITS, -284		| BitMaps: base 4, rowBytes 2, bounds 8
	.set G_SRC0_BITS, -300
	.set G_DEST_BITS, -316
	.set G_RECT, -324		| a Rect: 0, 0, 1, 8
	.set G_RGB, -330		| an RGBColor
	.set G_PB, -464			| an HFS parameter block, 128 bytes
	.set BELOW_A5, 468
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH
	.set R_MAGIC, 0
	.set R_STAGE, 4
	.set R_BYTES, 8
	.set RECORD_SIZE, 16
	.set RECORD_MAGIC, 0x4F424931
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
	.set REDCOLOR, 205
	.set YELLOWCOLOR, 69
	.set WHITECOLOR, 30
	.set BLACKCOLOR, 33
