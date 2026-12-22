| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants for the GetCursor Resource Manager fixture.
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _GetResource, 0xA9A0
	.set _GetCursor, 0xA9B9
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _Write, 0xA003
	.set _Close, 0xA001
	.set LM_ResErr, 0xA60

	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

	.set G_RECORD, -192
	.set G_PB, -320
	.set BELOW_A5, 320
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

	.set R_MAGIC, 0
	.set R_CURSOR_H, 4
	.set R_CURSOR_ERR, 8
	.set R_FIRST_WORD, 10
	.set R_HOT_V, 12
	.set R_HOT_H, 14
	.set R_RESOURCE_H, 16
	.set R_RESOURCE_ERR, 20
	.set RECORD_SIZE, 24
	.set RECORD_MAGIC, 0x43555231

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
