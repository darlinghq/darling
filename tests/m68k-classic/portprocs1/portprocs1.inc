| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the own-port fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of tools/classic-gen
| (Multiversal, MIT); the offsets of the records are those of Inside Macintosh volume I (GrafPort, TERec).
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
	.set _NewWindow, 0xA913
	.set _DisposeWindow, 0xA914
	.set _OpenPort, 0xA86F
	.set _ClosePort, 0xA87D
	.set _SetPort, 0xA873
	.set _GetPort, 0xA874
	.set _SetStdProcs, 0xA8EA
	.set _StdText, 0xA882
	.set _StdRect, 0xA8A0
	.set _EraseRect, 0xA8A3
	.set _FrameRect, 0xA8A1
	.set _TENew, 0xA9D2
	.set _TEInsert, 0xA9DE
	.set _TEDispose, 0xA9CD

	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

	.set G_QD_THEPORT, -4
	.set G_RECORD, -304		| the result record, RECORD_SIZE bytes (below the 206 bytes of QuickDraw globals under A5)
	.set G_WIN, -308		| long: the WindowPtr
	.set G_TE, -312			| long: the TEHandle
	.set G_GOT, -316		| long: the port GetPort gave
	.set G_TEXTCALLS, -318		| word
	.set G_RECTCALLS, -320		| word
	.set G_PEN, -324		| long: pnLoc of the own port's record in the first text call
	.set G_SAMEPORT, -326		| word
	.set G_PORT, -436		| the program's own GrafPort, 108 bytes
	.set G_PROCS, -520		| the QDProcs record
	.set G_PB, -648			| an HFS parameter block, 128 bytes
	.set BELOW_A5, 648
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

	.set P_TEXT, 0
	.set P_RECT, 8
	.set PROCS_SIZE, 80
	.set GRAFPROCS, 104
	.set PNLOC, 48
	.set TE_INPORT, 82

| The result record, written big-endian to the file PORTPROCS1.result.
	.set R_MAGIC, 0			| 'PPR1'
	.set R_INPORT, 4		| word: 1 when the TextEdit record's inPort is the address of the program's port
	.set R_TEXTCALLS, 6		| word: calls of the port's text procedure by TEInsert, the window being the current port
	.set R_SAMEPORT, 8		| word: 1 when thePort was the program's port in the text procedure
	.set R_PEN, 10			| long: pnLoc (v, h) in the port's record during the first text call
	.set R_GETPORT, 14		| word: 1 when GetPort after SetPort gave the program's port
	.set R_RECTCALLS, 16		| word: calls of the port's rectangle procedure by TEInsert
	.set R_STRAY, 18		| word: 1 when traps still ran after the port's grafProcs field came to hold an address of nothing
	.set RECORD_SIZE, 48
	.set RECORD_MAGIC, 0x50505231
	.set STRAY, 0x74696F6E		| what memory that once held a port record may hold later (here text, "tion"): no readable address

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
