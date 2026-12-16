| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the video driver fixture vdrv1 (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of tools/classic-gen
| (Multiversal, MIT); the records are those of the video driver interface (Designing Cards and Drivers for the Macintosh Family, "Video Drivers").
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _Write, 0xA003
	.set _Close, 0xA001
	.set _Control, 0xA004
	.set _Status, 0xA005
	.set _InitGraf, 0xA86E
	.set _InitFonts, 0xA8FE
	.set _InitWindows, 0xA912
	.set _InitMenus, 0xA930
	.set _TEInit, 0xA9CC
	.set _InitDialogs, 0xA97B
	.set _NewWindow, 0xA913
	.set _GetMainDevice, 0xAA2A
	.set _TickCount, 0xA975
	.set _WaitNextEvent, 0xA860

	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

| The A5 world. The QuickDraw globals end with thePort at -4(A5) and begin at -130.
	.set G_QD_THEPORT, -4
	.set G_RECORD, -300		| the result record, RECORD_SIZE bytes
	.set G_PB, -430			| a device parameter block, 128 bytes
	.set G_ERECORD, -440		| VDSetEntryRecord: csTable (long), csStart (word), csCount (word)
	.set G_SPECS, -480		| four ColorSpecs, 8 bytes each
	.set G_GREC, -484		| VDGammaRecord: csGTable (long)
	.set G_SWREC, -500		| VDSwitchInfoRec: csMode (word), csData (long), csPage (word), csBaseAddr (long), csReserved (long)
	.set G_GAMMA, -800		| a gamma table of one channel of 256 bytes: 12 + 256 bytes
	.set G_EVENT, -820		| an EventRecord, 16 bytes
	.set G_BASE, -824		| long: the main device's base address
	.set G_ROWBYTES, -826		| word: its row size
	.set BELOW_A5, 840
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The result record, written big-endian to the file VDRV1.result.
	.set R_MAGIC, 0			| 'VDV1'
	.set R_STAGE, 4			| word: the number of the last stage that was reached
	.set R_REF, 6			| word: gdRefNum of the main device
	.set R_ERR_CURMODE, 8		| word: cscGetCurMode result
	.set R_MODE0, 10		| word: csMode it gave (the depth mode of the screen before the change)
	.set R_ERR_SWITCH, 12		| word: cscSwitchMode to the 8-bit mode
	.set R_MODE1, 14		| word: csMode that cscGetCurMode gives after
	.set R_DEPTH, 16		| word: pixelSize of the main device's pixel map after the change
	.set R_ROWBYTES, 18		| word: its rowBytes without the flag bits
	.set R_BOUNDS, 20		| 4 words: its bounds (top, left, bottom, right)
	.set R_GDRECT, 28		| 4 words: gdRect of the device
	.set R_BASE, 36			| long: its baseAddr
	.set R_ERR_SETENT, 40		| word: cscSetEntries
	.set R_ERR_GETENT, 42		| word: cscGetEntries
	.set R_GOT_INDEX, 44		| word: value of the second entry read back
	.set R_GOT_RGB, 46		| 3 words: its red, green, blue
	.set R_ERR_GETGAMMA, 52		| word: cscGetGamma
	.set R_GAMMA_PTR, 54		| long: the table it gave
	.set R_GAMMA_CHAN, 58		| word: gChanCnt of that table
	.set R_GAMMA_CNT, 60		| word: gDataCnt
	.set R_GAMMA_WIDTH, 62		| word: gDataWidth
	.set R_ERR_SETGAMMA, 64		| word: cscSetGamma with a table of zeros
	.set R_ERR_GAMMA_NIL, 66	| word: cscSetGamma with no table
	.set R_ERR_BADREF, 68		| word: cscGetCurMode on a driver number that no screen has (badUnitErr, -21)
	.set R_ERR_BADCODE, 70		| word: a status call that the driver does not have (statusErr, -18)
	.set RECORD_SIZE, 72
	.set RECORD_MAGIC, 0x56445631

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
	.set PM_ROWBYTES, 4
	.set PM_BOUNDS, 6
	.set PM_PIXELSIZE, 32
