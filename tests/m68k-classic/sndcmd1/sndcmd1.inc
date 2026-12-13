| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the sndcmd1 fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of tools/classic-gen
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
	.set CurStackBase, 0x908

| The jump table: A5 offset of the table (CODE 0 header), one 8-byte entry (main, segment 1).
	.set JT_OFFSET, 32
	.set JT_LENGTH, 8
| The A5 world. Below A5: the QuickDraw globals InitGraf fills (130 bytes, ending with thePort at -4(A5)), then the application's.
	.set G_QD_THEPORT, -4
	.set G_RECORD, -176		| the result record, RECORD_SIZE bytes
	.set G_WINDOW, -180		| long: the window
	.set G_PB, -328			| an HFS parameter block, 128 bytes
	.set BELOW_A5, 384
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH
| The result record, written big-endian to the file SNDCMD1.result.
	.set R_MAGIC, 0			| 'SND1'
	.set R_NEW, 4			| word: SndNewChannel's result (0)
	.set R_CMD, 6			| word: SndDoCommand's result for a bufferCmd whose header pointer has a flag in its high byte (0)
	.set R_AFTER, 8			| word: 0xABCD, written after the calls
	.set R_CMD2, 10			| word: SndDoCommand's result for a header whose samplePtr is in low memory (0)
	.set R_CMD3, 12			| word: SndDoCommand's result for a header whose samplePtr has a flag in its high byte (0)
	.set _SndDisposeChannel, 0xA801
	.set _SndDoCommand, 0xA803
	.set _SndNewChannel, 0xA807
	.set G_CHAN, -380		| long
	.set G_CMD, -376		| 8 bytes: the SndCommand
	.set RECORD_SIZE, 32
	.set RECORD_MAGIC, 0x534E4431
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
