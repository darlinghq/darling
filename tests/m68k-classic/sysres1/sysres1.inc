| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the System resources fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of
| tools/classic-gen (Multiversal, MIT); frames follow Inside Macintosh volume I "Using Assembly Language" (I-90, I-91).
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _GetResource, 0xA9A0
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
	.set BELOW_A5, 320
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The result record, written big-endian to the file SYR1.result.
	.set R_MAGIC, 0			| 'SYR1'
	.set R_PUT_RECT, 4		| 8 bytes: the rectangle of GetResource('DLOG', -3999) (top, left, bottom, right)
	.set R_GET_RECT, 12		| 8 bytes: the same for DLOG -4000
	.set R_GET_PUT, 20		| long: the handle of GetResource('DLOG', -3999)
	.set R_GET1_PUT, 24		| long: the handle of Get1Resource('DLOG', -3999)
	.set R_GET_PAT, 28		| long: the handle of GetResource('PAT#', 0)
	.set R_GET1_PAT, 32		| long: the handle of Get1Resource('PAT#', 0)
	.set R_PAT_COUNT, 36		| word: the first word of the data of the PAT# 0 handle (the count of patterns)
	.set R_GET_MISSING, 38		| word: ResError after GetResource('DLOG', -3998), which no file has
	.set R_GET_MISSING_H, 40	| long: its handle
	.set R_GET1_ERR, 44		| word: ResError after Get1Resource('PAT#', 0)
	.set RECORD_SIZE, 46
	.set RECORD_MAGIC, 0x53595231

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
