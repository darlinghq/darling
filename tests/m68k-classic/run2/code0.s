| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 0 of the run-loop fixture: the A5 world sizes and the jump table (Inside Macintosh: Processes, Segment Manager,
| figure 7-2).
	.include "run2.inc"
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

	jt_entry ENTRY_OFFSET, 1	| main, in segment 1
	jt_entry ENTRY_OFFSET, 2	| the value routine, in segment 2
