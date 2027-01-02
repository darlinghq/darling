| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the CopyBits fixture copybits1 (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of
| tools/classic-gen (Multiversal, MIT); the QDExtensions selectors (D0: the parameter bytes in the high word, the routine in the low word)
| are Multiversal's.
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
	.set _QDExtensions, 0xAB1D
	.set _SetPort, 0xA873
	.set _SetRect, 0xA8A7
	.set _PaintRect, 0xA8A2
	.set _EraseRect, 0xA8A3
	.set _RGBForeColor, 0xAA14
	.set _GetCPixel, 0xAA17
	.set _CopyBits, 0xA8EC
	.set _HidePen, 0xA896
	.set _ShowPen, 0xA897
	.set _NewCWindow, 0xAA45
	.set _DisposeWindow, 0xA914
	.set _GetMainDevice, 0xAA2A
	.set _GetPicture, 0xA9BC
	.set _GetCWMgrPort, 0xAA48
	.set _DrawPicture, 0xA8F6
	.set _PaletteDispatch, 0xAAA2
	.set SEL_SETDEPTH, 0x0A13

	.ifndef VARIANTS
	.set VARIANTS, 4
	.endif
	.ifndef USE_PICT
	.set USE_PICT, 0
	.endif
	.ifndef SCREEN_DEPTH
	.set SCREEN_DEPTH, 8
	.endif

	.set SEL_NEWGWORLD, 0x00160000
	.set SEL_LOCKPIXELS, 0x00040001
	.set SEL_UNLOCKPIXELS, 0x00040002
	.set SEL_DISPOSEGWORLD, 0x00040004
	.set SEL_GETGWORLD, 0x00080005
	.set SEL_SETGWORLD, 0x00080006
	.set SEL_GETGWORLDPIXMAP, 0x00040017

	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

	.set G_QD_THEPORT, -4
	.set G_QD_SCREENBITS, -126
	.set G_RECORD, -480		| the result record, RECORD_SIZE bytes (it ends below the 206 bytes of QuickDraw globals under A5: a record that reached them would overwrite qd.screenBits)
	.set G_GW, -484			| long: the GWorldPtr
	.set G_OLDPORT, -488
	.set G_OLDDEV, -492
	.set G_PM, -496
	.set G_RECT, -504		| a Rect: the world's bounds, also what is copied
	.set G_RECT2, -512		| a Rect: what is painted
	.set G_RGB, -520		| an RGBColor
	.set G_WIN, -524		| long: the window
	.set G_WRECT, -532		| a Rect: the window
	.set G_PIC, -536		| long: the PicHandle
	.set G_WMGR, -540		| long: the Window Manager's color port
	.set G_RECT3, -548		| a Rect: where the copy to the screen goes
	.set G_PB, -676			| an HFS parameter block, 128 bytes
	.set BELOW_A5, 676
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The result record, big-endian, in the file COPYBITS1.result: the magic, then for the worlds of 8, 16 and 32 bits a pixel and for the three ways
| to name the bitmaps (0: the BitMap at offset 2 of each port's record, 1: the world's PixMap and the window's BitMap at offset 2, 2: the BitMap
| at offset 2 of the world and the window's PixMap, 3: the BitMap at offset 2 of the world and qd.screenBits, read back through the Window
| Manager's port) the RGBColor read from the window at three places after the CopyBits: the middle of the red
| square, the middle of the blue square and a place of neither (white).
	.set R_MAGIC, 0			| 'CPB1'
	.set R_TRIAL, 4			| twelve records of 18 bytes: for each way to name the bitmaps the three depths
	.set TRIAL_SIZE, 18
	.set R_WORLD, 220		| for each depth the two pixels (6 bytes each) of the world itself, read before the copy
	.set R_SB, 256			| qd.screenBits after SetDepth: baseAddr (long), rowBytes (word), bounds (4 words)
	.set R_NV, 270			| word: the number of ways to name the bitmaps that ran
	.set R_MD, 272			| the main device's pixel map after SetDepth: baseAddr (long), rowBytes (word), bounds (4 words)
	.set R_PICT_TEXT, 286		| byte: the four text opcodes placed their glyphs at the recorded text locations
	.set GD_PMAP, 22		| gdPMap in a GDevice
	.set RECORD_SIZE, 288
	.set RECORD_MAGIC, 0x43504231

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
