| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the System Folder fixture sysfolder1 (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of tools/classic-gen
| (Multiversal, MIT); frames follow Inside Macintosh volume I "Using Assembly Language" (I-90, I-91).
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _HGetVInfo, 0xA207
	.set _Read, 0xA002
	.set _Write, 0xA003
	.set _Close, 0xA001
	.set _InitGraf, 0xA86E
	.set _InitFonts, 0xA8FE
	.set _InitWindows, 0xA912
	.set _InitMenus, 0xA930
	.set _TEInit, 0xA9CC
	.set _InitDialogs, 0xA97B

| The jump table: one routine in segment 1.
	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

| The A5 world. The QuickDraw globals end with thePort at -4(A5) and begin at -130.
	.set G_QD_THEPORT, -4
	.set G_PB, -300			| an HFS parameter block, 128 bytes
	.set G_RECORD, -440		| the result record, RECORD_SIZE bytes
	.set G_VREF, -450		| word: the volume reference number of the default volume
	.set G_DIRID, -454		| long: the directory ID of the blessed folder
	.set G_BUF, -466		| 8 bytes: what a file is read back into
	.set BELOW_A5, 480
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The result record, written big-endian to the file SYSFOLDER1.result.
	.set R_MAGIC, 0			| 'SYF1'
	.set R_STAGE, 4			| word: the number of the last check that was reached
	.set R_VINFO_ERR, 6		| word: PBHGetVInfo's result
	.set R_DIRID, 8			| long: ioVFndrInfo[0], the blessed folder's directory ID
	.set R_FILE1, 12		| a file made in the blessed folder: 5 words (create, open for writing, write, open for reading, read) and 8 bytes read back (18 bytes)
	.set R_FILE2, 30		| the same in the folder Preferences of the blessed folder (the name ':Preferences:SYSF1 Prefs'): 18 bytes
	.set RECORD_SIZE, 48
	.set RECORD_MAGIC, 0x53594631

	.set PB_SIZE, 128
	.set IO_RESULT, 16
	.set IO_NAMEPTR, 18
	.set IO_VREFNUM, 22
	.set IO_REFNUM, 24
	.set IO_PERMSSN, 27
	.set IO_VOLINDEX, 28
	.set IO_BUFFER, 32
	.set IO_REQCOUNT, 36
	.set IO_POSMODE, 44
	.set IO_POSOFFSET, 46
	.set IO_DIRID, 48
	.set IO_VFNDRINFO, 90
	.set FS_RD_PERM, 1
	.set FS_WR_PERM, 2
	.set FS_FROM_START, 1
	.set DUP_FN_ERR, -48
