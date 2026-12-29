| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the screen depth fixture scrdepth1 (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of tools/classic-gen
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
	.set _GetNextEvent, 0xA970
	.set _GetMainDevice, 0xAA2A

| The jump table: one routine in segment 1.
	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

| The A5 world. The QuickDraw globals end with thePort at -4(A5) and begin at -130.
	.set G_QD_THEPORT, -4
	.set G_SB_BASE, -126		| qd.screenBits: baseAddr, rowBytes, bounds
	.set G_SB_ROWBYTES, -122
	.set G_SB_BOUNDS, -120
	.set G_RECORD, -174		| the result record, RECORD_SIZE bytes
	.set G_PB, -304			| an HFS parameter block, 128 bytes
	.set G_EVENT, -320		| an EventRecord, 16 bytes
	.set BELOW_A5, 340
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| Low memory (Inside Macintosh volume III, "Summary of the Toolbox"; Imaging With QuickDraw, "Graphics Devices")
	.set LM_SCREENROW, 0x106	| word: the row size of the main screen
	.set LM_SCRNBASE, 0x824		| long: the base address of the main screen

| A GDevice and a PixMap (Imaging With QuickDraw, "Graphics Devices" and "Color QuickDraw")
	.set GD_PMAP, 22
	.set PM_BASEADDR, 0
	.set PM_ROWBYTES, 4
	.set PM_PIXELSIZE, 32

| The result record, written big-endian to the file SCRDEPTH1.result.
	.set R_MAGIC, 0			| 'SDP1'
	.set R_STAGE, 4			| word: the number of the last step that was reached (3)
	.set R_DEPTH, 6			| word: pixelSize of the main device's pixel map after InitGraf
	.set R_PM_BASE, 8		| long: its baseAddr
	.set R_PM_ROWBYTES, 12		| word: its rowBytes without the flag bits
	.set R_SB_ROWBYTES, 14		| word: qd.screenBits.rowBytes
	.set R_SB_BASE, 16		| long: qd.screenBits.baseAddr
	.set R_SCRNBASE, 20		| long: ScrnBase
	.set R_SCREENROW, 24		| word: ScreenRow
	.set R_DEPTH_LATER, 26		| word: pixelSize after the program went through its event loop
	.set R_SB_RIGHT, 28		| word: qd.screenBits.bounds.right
	.set R_SB_BOTTOM, 30		| word: qd.screenBits.bounds.bottom
	.set R_DEPTH_EARLY, 32		| word: pixelSize before InitGraf
	.set RECORD_SIZE, 36
	.set RECORD_MAGIC, 0x53445031

	.set PB_SIZE, 128
	.set IO_RESULT, 16
	.set IO_NAMEPTR, 18
	.set IO_REFNUM, 24
	.set IO_PERMSSN, 27
	.set IO_BUFFER, 32
	.set IO_REQCOUNT, 36
	.set IO_POSMODE, 44
	.set IO_POSOFFSET, 46
	.set FS_WR_PERM, 2
	.set FS_FROM_START, 1
	.set DUP_FN_ERR, -48
