| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the Package Manager fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of
| tools/classic-gen (Multiversal, MIT); frames follow Inside Macintosh volume I "Using Assembly Language" (I-90, I-91).
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _Write, 0xA003
	.set _Close, 0xA001
	.set _InitGraf, 0xA86E
	.set _InitPack, 0xA9E5
	.set _InitAllPacks, 0xA9E6

| The low-memory globals (addresses of the generated list, Multiversal).
	.set LM_MonkeyLives, 0x100
	.set LM_ScreenRow, 0x106
	.set LM_DoubleTime, 0x2F0
	.set LM_CaretTime, 0x2F4
	.set LM_MouseMask, 0x8D6
	.set LM_MouseOffset, 0x8DA
	.set LM_PaintWhite, 0x9DC
	.set LM_AppParmHandle, 0xAEC

| The jump table: one routine in segment 1.
	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

| The A5 world. The QuickDraw globals end with thePort at -4(A5) (Imaging With QuickDraw, Table 2-1): qd.white at -12(A5), qd.black at
| -20(A5), qd.gray at -28(A5) (patterns are 8 bytes), qd.screenBits at -126(A5).
	.set G_QD_THEPORT, -4
	.set G_QD_WHITE, -12
	.set G_QD_BLACK, -20
	.set G_QD_GRAY, -28
	.set G_QD_SCREENBITS, -126
	.set G_RECORD, -192		| the result record, RECORD_SIZE bytes
	.set G_PB, -320			| an HFS parameter block, 128 bytes
	.set BELOW_A5, 320
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The result record, written big-endian to the file IPK1.result.
	.set R_MAGIC, 0			| 'IPK1'
	.set R_STAGE, 4			| word: the number of the last call that returned
	.set R_SP, 6			| word: the stack pointer's low word after the calls less before them (0: InitPack popped its parameter)
	.set RECORD_SIZE, 8
	.set RECORD_MAGIC, 0x49504b31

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
