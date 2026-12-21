| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the fontfl1 fixture (our own source, GNU as syntax for m68k-elf). The trap words and the low-memory addresses are those of Inside
| Macintosh: Imaging With QuickDraw (Fonts) and the universal interfaces; frames follow Inside Macintosh volume I "Using Assembly Language" (I-90, I-91).
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _Write, 0xA003
	.set _Close, 0xA001
	.set _SetFScaleDisable, 0xA834
	.set _SetFractEnable, 0xA814
	.set FScaleDisable, 0x0A63
	.set FractEnable, 0x0BF4
	.set JT_OFFSET, 32
	.set JT_LENGTH, 8
	.set G_RECORD, -176		| the result record, RECORD_SIZE bytes
	.set G_PB, -304			| an HFS parameter block, 128 bytes
	.set BELOW_A5, 448
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH
| The result record, written to the file FONTFL1.result: the magic, then the flag bytes found after each call.
	.set R_MAGIC, 0			| FNF1
	.set R_SCALE_ON, 4		| byte: FScaleDisable after SetFScaleDisable(TRUE)
	.set R_SCALE_OFF, 5		| byte: FScaleDisable after SetFScaleDisable(FALSE)
	.set R_FRACT_ON, 6		| byte: FractEnable after SetFractEnable(TRUE)
	.set R_FRACT_OFF, 7		| byte: FractEnable after SetFractEnable(FALSE)
	.set RECORD_SIZE, 8
	.set RECORD_MAGIC, 0x464E4631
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
