| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the screen depth fixture depth24 (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of tools/classic-gen
| (Multiversal, MIT); the records are those of Inside Macintosh: Imaging With QuickDraw (Graphics Devices, Color Tables) and of the video drivers
| (Designing Cards and Drivers for the Macintosh Family).
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _Write, 0xA003
	.set _Close, 0xA001
	.set _Control, 0xA004
	.set _InitGraf, 0xA86E
	.set _InitFonts, 0xA8FE
	.set _InitWindows, 0xA912
	.set _InitMenus, 0xA930
	.set _TEInit, 0xA9CC
	.set _InitDialogs, 0xA97B
	.set _GetMainDevice, 0xAA2A
	.set _WaitNextEvent, 0xA860
	.set _PaletteDispatch, 0xAAA2
	.set _NewCWindow, 0xAA45
	.set _SetPort, 0xA873
	.set _RGBForeColor, 0xAA14
	.set _PaintRect, 0xA8A2
	.set _ShowWindow, 0xA915
	.set _DisposeWindow, 0xA914
	.set SEL_SETDEPTH, 0x0A13
	.set SEL_HASDEPTH, 0x0A14

	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

| The A5 world. The QuickDraw globals end with thePort at -4(A5) and begin at -130.
	.set G_QD_THEPORT, -4
	.set G_RECORD, -300		| the result record, RECORD_SIZE bytes
	.set G_PB, -430			| a device parameter block, 128 bytes
	.set G_ERECORD, -440		| VDSetEntryRecord: csTable (long), csStart (word), csCount (word)
	.set G_EVENT, -460		| an EventRecord, 16 bytes
	.set G_BASE, -464		| long: the main device's base address
	.set G_ROWBYTES, -466		| word: its row size
	.set G_REF, -468		| word: gdRefNum of the main device
	.set G_WIN, -472		| long: the window
	.set G_RECT, -480		| a Rect, 8 bytes
	.set G_COLOR, -486		| an RGBColor, 6 bytes
	.set G_GD, -490			| long: the main device
	.set BELOW_A5, 500
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The result record, written big-endian to the file DEPTH24.result.
	.set R_MAGIC, 0			| 'DEP1'
	.set R_STAGE, 4			| word: the number of the last stage that was reached
	.set R_HAS4, 6			| word: HasDepth(4, 0, 0) before SetDepth
	.set R_HAS2, 8			| word: HasDepth(2, 0, 0)
	.set R_HAS5, 10			| word: HasDepth(5, 0, 0)
	.set R_SET4, 12			| word: SetDepth(4, 1, 1)
	.set R_HAS4B, 14		| word: HasDepth(4, 1, 1) afterwards
	.set R_D4_DEPTH, 16		| word: pixelSize after SetDepth(4)
	.set R_D4_ROWBYTES, 18		| word: rowBytes without the flag bits
	.set R_D4_BOUNDS, 20		| 4 words: the pixel map's bounds
	.set R_D4_GDRECT, 28		| 4 words: gdRect
	.set R_D4_CTSIZE, 36		| word: ctSize of pmTable
	.set R_D4_CTFLAGS, 38		| word: ctFlags
	.set R_D4_E1, 40		| 3 words: entry 1
	.set R_D4_E15, 46		| 3 words: entry 15
	.set R_D4_TYPE, 52		| word: pixelType
	.set R_D4_CMP, 54		| word: cmpSize
	.set R_SET2, 56			| word: SetDepth(2, 0, 0)
	.set R_D2_DEPTH, 58		| word: pixelSize after SetDepth(2)
	.set R_D2_ROWBYTES, 60		| word
	.set R_D2_BOUNDS, 62		| 4 words
	.set R_D2_CTSIZE, 70		| word
	.set R_D2_E1, 72		| 3 words: entry 1
	.set R_D2_E2, 78		| 3 words: entry 2
	.set R_ERR_SETENT, 84		| word: cscSetEntries of the 4-bit screen's hardware table
	.set R_BASE4, 86		| long: baseAddr at 4 bits
	.set R_SET8, 90			| word: SetDepth(8, 0, 0) at the end
	.set R_D8_DEPTH, 92		| word: pixelSize after that
	.set R_STAGE_END, 94
	.set RECORD_SIZE, 96
	.set RECORD_MAGIC, 0x44455031

	.set PB_SIZE, 128
	.set IO_RESULT, 16
	.set IO_NAMEPTR, 18
	.set IO_REFNUM, 24
	.set IO_CSCODE, 26
	.set IO_CSPARAM, 28
	.set IO_PERMSSN, 27
	.set IO_BUFFER, 32
	.set IO_REQCOUNT, 36
	.set IO_POSMODE, 44
	.set IO_POSOFFSET, 46
	.set FS_WR_PERM, 2
	.set FS_FROM_START, 1
	.set DUP_FN_ERR, -48
	.set GD_REFNUM, 0		| GDevice: gdRefNum
	.set GD_PMAP, 22		| gdPMap
	.set GD_RECT, 34		| gdRect
	.set PM_BASEADDR, 0
	.set PM_ROWBYTES, 4
	.set PM_BOUNDS, 6
	.set PM_TYPE, 30
	.set PM_PIXELSIZE, 32
	.set PM_CMPSIZE, 36
	.set PM_TABLE, 42
