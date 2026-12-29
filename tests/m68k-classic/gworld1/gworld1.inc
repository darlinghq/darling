| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the offscreen world fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of
| tools/classic-gen (Multiversal, MIT); frames follow Inside Macintosh volume I "Using Assembly Language" (I-90, I-91); the QDExtensions
| selectors (D0: the parameter bytes in the high word, the routine in the low word) are Multiversal's.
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
	.set _StripAddress, 0xA055
	.set _GetPort, 0xA874
	.set _PenNormal, 0xA89E
	.set _SetRect, 0xA8A7
	.set _PaintRect, 0xA8A2
	.set _EraseRect, 0xA8A3
	.set _RecoverHandle, 0xA128
	.set _GetHandleSize, 0xA025

	.set SEL_NEWGWORLD, 0x00160000
	.set SEL_LOCKPIXELS, 0x00040001
	.set SEL_UNLOCKPIXELS, 0x00040002
	.set SEL_UPDATEGWORLD, 0x00160003
	.set SEL_DISPOSEGWORLD, 0x00040004
	.set SEL_GETGWORLD, 0x00080005
	.set SEL_SETGWORLD, 0x00080006
	.set SEL_GETGWORLDPIXMAP, 0x00040017

	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

	.set G_QD_THEPORT, -4
	.set G_RECORD, -240		| the result record, RECORD_SIZE bytes (below the 206 bytes of QuickDraw globals under A5)
	.set G_GW, -244			| long: the GWorldPtr
	.set G_OLDPORT, -248		| long: the port GetGWorld gave before the world was current
	.set G_OLDDEV, -252		| long: its device
	.set G_PM, -256			| long: the world's PixMapHandle
	.set G_TMPPORT, -260
	.set G_TMPDEV, -264
	.set G_RECT, -272		| a Rect: the world's bounds
	.set G_RECT2, -280		| a Rect: what is painted
	.set G_PB, -408			| an HFS parameter block, 128 bytes
	.set BELOW_A5, 408
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The result record, written big-endian to the file GWORLD1.result.
	.set R_MAGIC, 0			| 'GWD1'
	.set R_RESTORED, 4		| word: 1 when SetGWorld(old port) made GetGWorld give the old port again
	.set R_UPD, 8			| long: UpdateGWorld's result for the same size and depth
	.set R_TRIAL1, 16		| a trial record for 8 bits a pixel, then one for 32 bits
	.set R_TRIAL2, 32
	.set R_IMAGE1, 48		| an image record for the 8-bit world, then one for the 32-bit world
	.set R_IMAGE2, 56
	.set RECORD_SIZE, 64
	.set RECORD_MAGIC, 0x47574431
| a trial record
	.set T_ERR, 0			| word: NewGWorld's result
	.set T_LOCK, 2			| word: LockPixels' result
	.set T_DEPTH, 4			| word: the pixel map's pixelSize
	.set T_ROWBYTES, 6		| word: its rowBytes without the flag bits
	.set T_INSIDE, 8		| long: the pixel inside the painted rectangle
	.set T_OUTSIDE, 12		| long: a pixel outside it (erased)
| an image record: the pixel image is a relocatable block of the heap (Inside Macintosh: Imaging With QuickDraw, "Offscreen Graphics Worlds")
	.set I_HANDLE, 0		| word: 1 when RecoverHandle(baseAddr) gave a handle whose master pointer is the base address
	.set I_SIZE, 4			| long: GetHandleSize of that handle
| two more words of the record, after R_UPD
	.set R_CURGW, 6			| word: bit 0 when GetGWorld, bit 1 when GetPort gave the world after SetGWorld(world)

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
