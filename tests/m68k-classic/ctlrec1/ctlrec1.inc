| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the ctlrec1 fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of tools/classic-gen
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
	.set _NewControl, 0xA954
	.set _GetCtlValue, 0xA960
	.set _SetCtlValue, 0xA963
	.set _GetCRefCon, 0xA95A
	.set _SetCRefCon, 0xA95B

| The jump table: A5 offset of the table (CODE 0 header), one 8-byte entry (main, segment 1).
	.set JT_OFFSET, 32
	.set JT_LENGTH, 8
| The A5 world. Below A5: the QuickDraw globals InitGraf fills (130 bytes, ending with thePort at -4(A5)), then the application's.
	.set G_QD_THEPORT, -4
	.set G_RECORD, -176		| the result record, RECORD_SIZE bytes
	.set G_WINDOW, -180		| long: the window
	.set G_PB, -328			| an HFS parameter block, 128 bytes
	.set BELOW_A5, 336
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH
| The result record, written big-endian to the file CTLREC1.result.
	.set R_MAGIC, 0			| 'CRC1'
	.set R_RFCON, 4			| long: contrlRfCon read from the record after _NewControl
	.set R_TOPLEFT, 8		| long: the top and left of contrlRect
	.set R_GOTREFCON, 12		| long: _GetCRefCon after the program wrote contrlRfCon
	.set R_SETREFCON, 16		| long: contrlRfCon after _SetCRefCon
	.set R_SETVALUE, 20		| word: contrlValue after _SetCtlValue
	.set R_GOTVALUE, 22		| word: _GetCtlValue after the program wrote contrlValue
	.set G_CTL, -184		| long: the control found
	.set G_WSTORE, -520		| the window's storage, 156 bytes
	.set BELOW_A5, 536
	.set RECORD_SIZE, 32
	.set RECORD_MAGIC, 0x43524331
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
