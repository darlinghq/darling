| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the stale TextEdit selection fixture tesel1 (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of tools/classic-gen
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
	.set _OpenPort, 0xA86F
	.set _TENew, 0xA9D2
	.set _TESetText, 0xA9CF
	.set _TESetSelect, 0xA9D1
	.set _TECalText, 0xA9D0
	.set _TESetJust, 0xA9DF
	.set _NewHandle, 0xA122

| The jump table: one routine in segment 1.
	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

| The A5 world. The QuickDraw globals end with thePort at -4(A5) and begin at -130.
	.set G_QD_THEPORT, -4
	.set G_PB, -300			| an HFS parameter block, 128 bytes
	.set G_RECORD, -440		| the result record, RECORD_SIZE bytes
	.set G_PORT, -600		| the GrafPort of OpenPort, 108 bytes
	.set BELOW_A5, 700
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| Offsets of the TERec (Inside Macintosh: Text, chapter 2)
	.set TE_SELSTART, 32
	.set TE_SELEND, 34
	.set TE_TELENGTH, 60
	.set TE_HTEXT, 62
	.set TE_NLINES, 94

| The result record, written big-endian to the file TESEL1.result.
	.set R_MAGIC, 0			| 'TES1'
	.set R_STAGE, 4			| word: the number of the last call that returned
	.set R_NLINES, 6			| word: the record's nLines after TECalText
	.set RECORD_SIZE, 8
	.set RECORD_MAGIC, 0x54455331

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
