| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the fixture report1 (our own source, GNU as syntax for m68k-elf).
	.set _LoadSeg, 0xA9F0
	.set _InitGraf, 0xA86E
	.set _SlotManager, 0xA06E

| The jump table: one routine in segment 1.
	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

| The A5 world. The QuickDraw globals end with thePort at -4(A5).
	.set G_QD_THEPORT, -4
	.set BELOW_A5, 304
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH
