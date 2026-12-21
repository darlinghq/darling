| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the System beep fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of
| tools/classic-gen (Multiversal, MIT); frames follow Inside Macintosh volume I "Using Assembly Language" (I-90, I-91).
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _GetResource, 0xA9A0
	.set _GetHandleSize, 0xA025
	.set _SndNewChannel, 0xA807
	.set _SndDisposeChannel, 0xA801
	.set _SndPlay, 0xA805
	.set _Get1Resource, 0xA81F
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _Write, 0xA003
	.set _Close, 0xA001
	.set LM_ResErr, 0xA60

| The jump table: one routine in segment 1.
	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

	.set G_RECORD, -192		| the result record, RECORD_SIZE bytes
	.set G_PB, -320			| an HFS parameter block, 128 bytes
	.set G_CHAN, -324		| long: the sound channel
	.set BELOW_A5, 328
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The result record, written big-endian to the file SND65.result.
	.set R_MAGIC, 0			| 'SND6'
	.set R_GET_H, 4			| long: the handle of GetResource('snd ', 65)
	.set R_GET_ERR, 8		| word: ResError after it
	.set R_GET1_H, 10		| long: the handle of Get1Resource('snd ', 65)
	.set R_GET1_ERR, 14		| word: ResError after it
	.set R_SIZE, 16			| long: the size of the resource data
	.set R_NEW, 20			| word: SndNewChannel's result
	.set R_PLAY, 22			| word: SndPlay on that channel (synchronous)
	.set R_PLAY_NIL, 24		| word: SndPlay on a NIL channel (the Sound Manager allocates one)
	.set R_AFTER, 26		| word: 0xABCD, written after the calls
	.set RECORD_SIZE, 28
	.set RECORD_MAGIC, 0x534E4436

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
