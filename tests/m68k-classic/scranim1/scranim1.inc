| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the palette animation fixture scranim1 (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of
| tools/classic-gen (Multiversal, MIT); the records are those of Inside Macintosh: Imaging With QuickDraw (Graphics Devices, Color Tables,
| CGrafPort) and Advanced Color Imaging (Palette Manager).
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
	.set _GetMainDevice, 0xAA2A
	.set _WaitNextEvent, 0xA860
	.set _NewCWindow, 0xAA45
	.set _NewHandleClear, 0xA322
	.set _NewHandle, 0xA122
	.set _GetHandleSize, 0xA025
	.set _NewPalette, 0xAA91
	.set _SetPalette, 0xAA95
	.set _ActivatePalette, 0xAA94
	.set _Palette2CTab, 0xAAA0
	.set _AnimatePalette, 0xAA9A

	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

| The A5 world. The QuickDraw globals end with thePort at -4(A5) and begin at -130.
	.set G_QD_THEPORT, -4
	.set G_RECORD, -300		| the result record, RECORD_SIZE bytes
	.set G_PB, -430			| a file parameter block, 128 bytes
	.set G_EVENT, -460		| an EventRecord, 16 bytes
	.set G_BASE, -464		| long: the main device's base address
	.set G_ROWBYTES, -466		| word: its row size
	.set G_WIN, -472		| long: the window
	.set G_RECT, -480		| a Rect, 8 bytes
	.set G_PAL, -484		| long: the palette
	.set G_CTAB, -488		| long: the color table that AnimatePalette takes its colors from
	.set G_SMALL, -492		| long: an 8-byte handle that Palette2CTab must grow
	.set G_GD, -496			| long: the main device
	.set BELOW_A5, 520
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The window: a plainDBox whose content is (WIN_TOP, WIN_LEFT) to (WIN_TOP + 100, WIN_LEFT + 100) in global coordinates
	.set WIN_TOP, 150
	.set WIN_LEFT, 300
| The entry that is animated, and the blocks of 60 x 40 pixels written with it (global top left corners)
	.set ENTRY, 200
	.set A_X, 40			| block A: into the screen's memory, on the desk
	.set A_Y, 100
	.set B_X, 320			| block B: into the screen's memory, inside the window's content
	.set B_Y, 170
	.set C_X, 140			| block C: through the window's pixel map, on the desk outside the window
	.set C_Y, 100

| The result record, written big-endian to the file SCRANIM1.result.
	.set R_MAGIC, 0			| 'SAN1'
	.set R_STAGE, 4			| word: the number of the last stage that was reached
	.set R_DEPTH, 6			| word: pixelSize of the main device
	.set R_CT_SIZE, 8		| word: ctSize of the cleared 2056-byte handle after Palette2CTab
	.set R_SMALL_SIZE, 10		| long: GetHandleSize of the 8-byte handle after Palette2CTab
	.set R_SMALL_CTSIZE, 14		| word: its ctSize
	.set R_E1, 16			| 3 words: entry ENTRY of the main device's table after the first AnimatePalette
	.set R_E2, 22			| 3 words: after the second
	.set R_PM_BOUNDS, 28		| 4 words: the bounds of the window's pixel map
	.set R_STAGE_END, 36
	.set RECORD_SIZE, 40
	.set RECORD_MAGIC, 0x53414E31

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
	.set GD_PMAP, 22		| GDevice: gdPMap
	.set PM_BASEADDR, 0
	.set PM_ROWBYTES, 4
	.set PM_BOUNDS, 6
	.set PM_PIXELSIZE, 32
	.set PM_TABLE, 42
	.set CPORT_PMAP, 2		| CGrafPort: portPixMap
	.set CT_SIZE, 6
	.set CT_TABLE, 8
