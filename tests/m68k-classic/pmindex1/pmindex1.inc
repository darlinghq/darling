| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the port pixel value fixture pmindex1 (our own source, GNU as syntax for m68k-elf). Record offsets follow Inside Macintosh:
| Imaging With QuickDraw (CGrafPort, PixMap).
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
	.set _NewCWindow, 0xAA45
	.set _SetPort, 0xA873
	.set _OpenPort, 0xA86F
	.set _ClosePort, 0xA87D
	.set _GetCTable, 0xAA18
	.set _NewPalette, 0xAA91
	.set _ActivatePalette, 0xAA94
	.set _SetPalette, 0xAA95
	.set _PmForeColor, 0xAA97
	.set _PmBackColor, 0xAA98
	.set _RGBForeColor, 0xAA14
	.set _RGBBackColor, 0xAA15
	.set _ForeColor, 0xA862
	.set _BackColor, 0xA863
	.set _Color2Index, 0xAA33
	.set _CopyBits, 0xA8EC
	.set _QDExtensions, 0xAB1D
	.set SEL_NEWGWORLD, 0x00160000
	.set SEL_LOCKPIXELS, 0x00040001
	.set SEL_GETGWORLDPIXMAP, 0x00040017

	.set PORT_PIXMAP, 2		| CGrafPort.portPixMap
	.set PORT_FGCOLOR, 80
	.set PORT_BKCOLOR, 84
	.set PM_BASE, 0
	.set PM_ROWBYTES, 4
	.set PM_BOUNDS, 6
	.set PM_PIXELSIZE, 32

	.set ENTRIES, 16
	.set SWATCH, 8			| pixels of an entry's swatch, in each direction
	.set PM_ANIMATED, 4

	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

	.set G_QD_THEPORT, -4
	.set G_RECORD, -360		| the result record, RECORD_SIZE bytes (below the 206 bytes of QuickDraw globals under A5)
	.set G_PB, -500			| an HFS parameter block, 128 bytes
	.set G_PORT, -620		| a GrafPort, 108 bytes
	.set G_GW, -624
	.set G_WINDOW, -628
	.set G_PALETTE, -632
	.set G_RECT, -640
	.set G_RGB, -648
	.set BELOW_A5, 660
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The result record, written big-endian to the file PMINDEX1.result
	.set R_MAGIC, 0			| 'PMI1'
	.set R_STAGE, 4			| word
	.set R_DEPTH, 6			| word: the window's pixelSize
	.set R_RGB_FG, 8		| long: fgColor after RGBForeColor
	.set R_RGB_FG_INDEX, 12		| long: Color2Index of that color
	.set R_RGB_BK, 16		| long: bkColor after RGBBackColor
	.set R_RGB_BK_INDEX, 20		| long: Color2Index of that color
	.set R_BLACK, 24		| long: fgColor after ForeColor(blackColor)
	.set R_WHITE, 28		| long: bkColor after BackColor(whiteColor)
	.set R_PM_BK, 32		| long: bkColor after PmBackColor(5)
	.set R_GP_FG, 36		| long: a new GrafPort's fgColor
	.set R_GP_BK, 40		| long: and bkColor
	.set R_GP_RED, 44		| long: fgColor after ForeColor(redColor)
	.set R_PM_FG, 48		| ENTRIES longs: fgColor after PmForeColor(i)
	.set R_SCREEN, R_PM_FG + 4 * ENTRIES	| ENTRIES bytes: a byte of the window's swatch i
	.set RECORD_SIZE, R_SCREEN + ENTRIES
	.set RECORD_MAGIC, 0x504D4931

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
