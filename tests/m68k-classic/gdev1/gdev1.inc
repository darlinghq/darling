| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the gdev1 fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of tools/classic-gen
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
	.set _GetDeviceList, 0xAA29
	.set _GetMainDevice, 0xAA2A
	.set _GetGDevice, 0xAA32
	.set _TestDeviceAttribute, 0xAA2C
	.set _NewRgn, 0xA8D8
	.set _DisposeRgn, 0xA8D9
	.set _DeviceLoop, 0xABCA
	.set GD_FLAGS, 20		| GDevice: gdFlags
	.set GD_PMAP, 22		| gdPMap
	.set GD_RECT, 34		| gdRect (top, left, bottom, right)
	.set PM_BOUNDS, 6		| PixMap: bounds
	.set PM_PIXELSIZE, 32		| pixelSize
	.set PM_PMTABLE, 42		| pmTable, the ColorTable handle
	.set CT_SIZE, 6			| ColorTable: ctSize

| The jump table: A5 offset of the table (CODE 0 header), one 8-byte entry (main, segment 1).
	.set JT_OFFSET, 32
	.set JT_LENGTH, 8
| The A5 world. Below A5: the QuickDraw globals InitGraf fills (130 bytes, ending with thePort at -4(A5)), then the application's.
	.set G_QD_THEPORT, -4
	.set G_RECORD, -192		| the result record, RECORD_SIZE bytes
	.set G_WINDOW, -196		| long: the window
	.set G_PB, -328			| an HFS parameter block, 128 bytes
	.set BELOW_A5, 336
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH
| The result record, written big-endian to the file GDEV1.result.
	.set R_MAGIC, 0			| 'GDV1'
	.set R_MAIN, 4			| long: the handle GetMainDevice returned
	.set R_PTR, 8			| long: the master pointer, the GDevice record's address
	.set R_PMAP, 12			| long: gdPMap, the PixMapHandle
	.set R_FLAGS, 16		| word: gdFlags
	.set R_WIDTH, 18		| word: gdRect.right - gdRect.left
	.set R_HEIGHT, 20		| word: gdRect.bottom - gdRect.top
	.set R_DEPTH, 22		| word: the pixelSize of the pixel map
	.set R_LIST, 24			| word: 1 if GetDeviceList returned the main device
	.set R_CUR, 26			| word: 1 if GetGDevice returned the main device
	.set R_ATTR_MAIN, 28		| word: TestDeviceAttribute(main, mainScreen) as the stack gave it
	.set R_ATTR_ACTIVE, 30		| word: TestDeviceAttribute(main, screenActive)
	.set R_CTAB, 32			| long: pmTable, the color table handle
	.set R_CTPTR, 36			| long: its master pointer, the ColorTable record's address
	.set R_CTSIZE, 40		| word: ctSize read through it
	.set R_PAD, 42
	.set R_LOOP_CALLS, 44		| word: calls of DeviceLoop's drawing procedure
	.set R_LOOP_DEPTH, 46		| word: screen depth passed to the procedure
	.set R_LOOP_FLAGS, 48		| word: device attribute flags passed to the procedure
	.set R_LOOP_PAD, 50
	.set R_LOOP_DEVICE, 52		| long: target device passed to the procedure
	.set R_LOOP_DATA, 56		| long: unchanged userData passed to the procedure
	.set RECORD_SIZE, 60
	.set RECORD_MAGIC, 0x47445631
	.set CALLBACK_DATA, 0x13572468
	.set ALL_DEVICES, 4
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
