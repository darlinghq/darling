| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 0 of the widthcache1 fixture: the A5 world sizes and the jump table (Inside Macintosh: Processes, Segment Manager, figure 7-2).
	.include "widthcache1.inc"
	.text
	.long ABOVE_A5
	.long BELOW_A5
	.long JT_LENGTH
	.long JT_OFFSET
	.word 0
	move.w #1,-(sp)
	.word _LoadSeg
