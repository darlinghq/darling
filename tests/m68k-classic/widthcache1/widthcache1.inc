| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the widthcache1 fixture (our own source, GNU as syntax for m68k-elf). The trap words and the low-memory addresses are those of
| Inside Macintosh (Font Manager, QuickDraw, Files, Operating System Utilities); frames follow Inside Macintosh volume I "Using Assembly
| Language" (I-90, I-91).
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
	.set Ticks, 0x016A
	.set WidthPtr, 0x0B10
	.set WidthTabHandle, 0x0B2A
	.set JT_OFFSET, 32
	.set JT_LENGTH, 8
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH
| Below A5: the QuickDraw globals (thePort at -4, 206 bytes), then the variables of the fixture
	.set BELOW_A5, 768
	.set G_INREC, -256		| the FMInput record: family, size, face, needBits, device, numer, denom (16 bytes)
	.set G_RECORD, -320		| the result record, RECORD_SIZE bytes
	.set G_PB, -512			| an HFS parameter block, 128 bytes
| The requests the fixture makes by turns: family, size, needBits
	.set GENEVA, 3
	.set CHICAGO, 0
	.set ROUNDS, 40			| each round asks for Geneva 9, Chicago 12 and Geneva 9 with needBits TRUE
| The result record, written to the file WIDTHCACHE1.result
	.set R_MAGIC, 0			| WTC1
	.set R_TICKS, 4			| long: the ticks the ROUNDS rounds took
	.set R_WRONG, 8			| long: the calls after which the table's fSize was not that of the request
	.set R_CALLS, 12		| long: the calls made
	.set R_TABG, 16			| long: the table's width of 'W' after the last Geneva 9 request (Fixed)
	.set R_TABC, 20			| long: the table's width of 'W' after the last Chicago 12 request
	.set R_CWG, 24			| word: CharWidth('W') in Geneva 9
	.set R_CWC, 26			| word: CharWidth('W') in Chicago 12
	.set RECORD_SIZE, 28
	.set RECORD_MAGIC, 0x57544331
	.set TAB_FSIZE, 1038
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
