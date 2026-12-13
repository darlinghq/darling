| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the fixconv1 fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of tools/classic-gen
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
	.set _Fix2X, 0xA843
	.set _X2Fix, 0xA844
	.set _Frac2X, 0xA845
	.set _X2Frac, 0xA846
	.set G_EXT, -420		| 10 bytes

| The jump table: A5 offset of the table (CODE 0 header), one 8-byte entry (main, segment 1).
	.set JT_OFFSET, 32
	.set JT_LENGTH, 8
| The A5 world. Below A5: the QuickDraw globals InitGraf fills (130 bytes, ending with thePort at -4(A5)), then the application's.
	.set G_QD_THEPORT, -4
	.set G_RECORD, -176		| the result record, RECORD_SIZE bytes
	.set G_WINDOW, -180		| long: the window
	.set G_PB, -328			| an HFS parameter block, 128 bytes
	.set BELOW_A5, 480
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH
| The result record, written big-endian to the file FIXCONV1.result.
	.set R_MAGIC, 0			| FXC1
	.set R_ONE_HALF, 4		| 10 bytes: Fix2X(0x00018000), 1.5
	.set R_NEG, 14			| 10 bytes: Fix2X(-65536), -1
	.set R_FIX_BACK, 24		| long: X2Fix of the 1.5 extended number (0x00018000)
	.set R_FRAC_BACK, 28		| long: X2Frac of Frac2X(0x20000000) (0x20000000)
	.set R_STACK, 32		| long: the stack pointer before the Fix2X call minus after it (4: the trap pops the number and leaves the result address)
	.set RECORD_SIZE, 36
	.set RECORD_MAGIC, 0x46584331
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
