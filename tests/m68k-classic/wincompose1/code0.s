| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 0 of the window composition fixture wincompose1: the A5 world sizes and the jump table (Inside Macintosh: Processes, Segment Manager).
	.include "wincompose1.inc"
	.text
	.long ABOVE_A5
	.long BELOW_A5
	.long JT_LENGTH
	.long JT_OFFSET

	.word ENTRY_OFFSET
	move.w #1,-(sp)
	.word _LoadSeg
