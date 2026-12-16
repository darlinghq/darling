| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the centry1 fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of tools/classic-gen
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
	.set _QDExtensions, 0xAB1D
	.set _SetRect, 0xA8A7
	.set _Color2Index, 0xAA33
	.set _Index2Color, 0xAA34
	.set _ProtectEntry, 0xAA3D
	.set _ReserveEntry, 0xAA3E
	.set _SetEntries, 0xAA3F
	.set _PaletteDispatch, 0xAAA2
	.set SEL_RESTOREDEVICECLUT, 0x00040002
	.set SEL_NEWGWORLD, 0x00160000
	.set SEL_SETGWORLD, 0x00080006
	.set ENTRY, 100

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
| The result record, written big-endian to the file CENTRY1.result.
	.set R_MAGIC, 0			| 'CEN1'
	.set R_ERR, 4			| word: NewGWorld's result
	.set R_BASE, 6			| word: Color2Index of the colour of entry 100 (100)
	.set R_RESERVED, 8		| long: Color2Index of it while entry 100 is reserved (not 100)
	.set R_UNRESERVED, 12		| long: Color2Index of it after ReserveEntry(100, FALSE) (100)
	.set R_PROT_CHANGED, 16		| word: 1 if SetEntries changed the colour of the protected entry
	.set R_UNPROT_CHANGED, 18	| word: 1 if SetEntries changed it after ProtectEntry(100, FALSE)
	.set R_RESTORED, 20		| word: 1 once RestoreDeviceClut(NIL) has returned
	.set G_GW, -184
	.set G_RECT, -192
	.set G_RGB, -198		| 6 bytes: the colour of entry 100
	.set G_RGB2, -204		| 6 bytes
	.set G_SPEC, -212		| 8 bytes: a ColorSpec
	.set RECORD_SIZE, 32
	.set RECORD_MAGIC, 0x43454E31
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
