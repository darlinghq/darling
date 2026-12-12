| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 0 of the segment-loading fixture: the A5 world sizes and the jump table (Inside Macintosh: Processes, Segment Manager,
| figure 7-2).
	.include "lseg1.inc"
	.text
	.long ABOVE_A5
	.long BELOW_A5
	.long JT_LENGTH
	.long JT_OFFSET

	.macro jt_entry offset, segment
	.word \offset
	move.w #\segment,-(sp)
	.word _LoadSeg
	.endm

	jt_entry 0, 1
	jt_entry 0, 2
	jt_entry 0, 3
	jt_entry 0, 4
	jt_entry 0, 5
	jt_entry 0, 6
	jt_entry 0, 7
