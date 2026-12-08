| SPDX-License-Identifier: GPL-3.0-only
| 'CODE' 2 of the M1 fixture: one routine, loaded by _LoadSeg when segment 1 calls it through the jump table. It
| calls segment 3 through the jump table in turn and returns the sum in D0.W, so a broken _LoadSeg rewrite of either
| segment's entries changes the result.
	.include "m1.inc"
	.text
seg2_start:
	.word JT_FIRST_SEG2, 1		| segment header: offset of this segment's first entry in the table, entry count
check:
	.if check - seg2_start != HEADER_SIZE + ENTRY_OFFSET
	.err
	.endif
	jsr JT_SEG3_VALUE(a5)
	addq.w #2,d0
	rts
