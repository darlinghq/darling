| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the Toolbox fixture tb1 (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of
| tools/classic-gen (Multiversal, MIT); frames follow Inside Macintosh volume I "Using Assembly Language" (I-90, I-91).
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
	.set _SetGrowZone, 0xA04B
	.set _UnpackBits, 0xA8D0
	.set _NewWindow, 0xA913
	.set _SetPort, 0xA873
	.set _BeginUpdate, 0xA922
	.set _EndUpdate, 0xA923
	.set _InvalRect, 0xA928
	.set _ValidRect, 0xA92A
	.set _FrontWindow, 0xA924
	.set _WaitNextEvent, 0xA860
	.set _RectInRgn, 0xA8E9

	.ifndef HOLD_PASSES
	.set HOLD_PASSES, 0
	.endif

| The jump table: one routine in segment 1.
	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

| The A5 world. The QuickDraw globals end with thePort at -4(A5).
	.set G_QD_THEPORT, -4
	.set G_RECORD, -184		| the result record, RECORD_SIZE bytes
	.set G_EVENT, -200		| an EventRecord, 16 bytes
	.set G_PB, -328			| an HFS parameter block, 128 bytes
	.set G_WRECA, -484		| the storage of window A: a WindowRecord, 156 bytes
	.set G_WRECB, -640		| the storage of window B
	.set G_SRCP, -644		| the application's pointer variables for UnpackBits
	.set G_DSTP, -648
	.set G_OUT, -660		| 12 bytes of output
	.set G_PACKED, -668		| 8 bytes of packed data
	.set BELOW_A5, 668
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The result record, written big-endian to the file TB1.result.
	.set R_MAGIC, 0			| 'TB1 '
	.set R_STAGE, 4			| word: the number of the last check that was reached (a trap that is not served ends the run before the next)
	.set R_FOUND1, 6		| word: 1 if an update event for window A came after NewWindow
	.set R_WIN, 8			| long: what NewWindow returned for the storage of window A
	.set R_STORAGE, 12		| long: the address of that storage
	.set R_PORTRECT, 16		| 4 words: portRect read from the storage
	.set R_EVT1, 24			| long: the message of that update event
	.set R_OUT, 28			| 8 bytes: the output of UnpackBits
	.set R_SRCD, 36			| long: srcPtr after UnpackBits minus its address before (the flag byte kept)
	.set R_DSTD, 40			| long: dstPtr likewise
	.set R_FOUND2, 44		| word: 1 if the rectangle is in the update region of window A after InvalRect (RectInRgn on updateRgn of the storage)
	.set R_FOUND3, 46		| word: 1 if the rectangle is in the update region after InvalRect and ValidRect of the same rectangle
	.set UPDATERGN, 122		| WindowRecord.updateRgn
	.set R_FRONT, 48		| long: FrontWindow after window B was made behind all (window A)
	.set RECORD_SIZE, 52
	.set RECORD_MAGIC, 0x54423120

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
