| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the width1 fixture (our own source, GNU as syntax for m68k-elf). The trap words and the low-memory addresses are those of Inside
| Macintosh (Font Manager, QuickDraw, Files); frames follow Inside Macintosh volume I "Using Assembly Language" (I-90, I-91).
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _Write, 0xA003
	.set _Close, 0xA001
	.set _InitGraf, 0xA86E
	.set _InitFonts, 0xA8FE
	.set _InitWindows, 0xA912
	.set _TextFont, 0xA887
	.set _TextSize, 0xA88A
	.set _CharWidth, 0xA88D
	.set _FMSwapFont, 0xA901
	.set WidthPtr, 0x0B10
	.set WidthTabHandle, 0x0B2A
	.set JT_OFFSET, 32
	.set JT_LENGTH, 8
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH
| Below A5: the QuickDraw globals (thePort at -4, 206 bytes), then the variables of the fixture
	.set BELOW_A5, 768
	.set G_INREC, -256		| the FMInput record: family, size, face, needBits, device, numer, denom (14 bytes)
	.set G_RECORD, -320		| the result record, RECORD_SIZE bytes
	.set G_PB, -512			| an HFS parameter block, 128 bytes
| The result record, written to the file WIDTH1.result
	.set R_MAGIC, 0			| WTB1
	.set R_PTR, 4			| long: WidthPtr
	.set R_HANDLE, 8		| long: the address that WidthTabHandle's handle points to
	.set R_TAB1, 12			| long: the table's width of '1' (Fixed)
	.set R_TABW, 16			| long: the table's width of 'W'
	.set R_CW1, 20			| word: CharWidth('1') of the same font
	.set R_CWW, 22			| word: CharWidth('W')
	.set R_FSIZE, 24		| word: the table's fSize
	.set R_TABSIZE, 26		| word: the table's tabSize
	.set RECORD_SIZE, 28
	.set RECORD_MAGIC, 0x57544231
	.set TAB_FSIZE, 1038
	.set TAB_TABSIZE, 1070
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
