| SPDX-License-Identifier: GPL-3.0-only
| 'CODE' 0 of the M1 fixture: the A5 world sizes and the jump table (Inside Macintosh: Processes, Segment Manager,
| figure 7-2). Four longs, then one 8-byte entry per exported routine in the unloaded state (figure 7-3): the
| routine's offset from the start of its segment, MOVE.W #segment,-(SP), _LoadSeg.
	.include "m1.inc"
	.text
	.long ABOVE_A5		| from A5 to the top of the application space: parameters and jump table
	.long BELOW_A5		| application globals
	.long JT_LENGTH
	.long JT_OFFSET		| A5 offset of the jump table, also CurJTOffset

	.macro jt_entry offset, segment
	.word \offset
	move.w #\segment,-(sp)
	.word _LoadSeg
	.endm

	jt_entry ENTRY_OFFSET, 1	| main, in segment 1
	jt_entry ENTRY_OFFSET, 2	| the check routine, in segment 2
	jt_entry ENTRY_OFFSET, 3	| the value routine, in segment 3
