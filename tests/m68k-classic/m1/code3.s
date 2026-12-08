| SPDX-License-Identifier: GPL-3.0-only
| 'CODE' 3 of the M1 fixture: the value routine segment 2 calls through the jump table.
	.include "m1.inc"
	.text
seg3_start:
	.word JT_FIRST_SEG3, 1
value:
	.if value - seg3_start != HEADER_SIZE + ENTRY_OFFSET
	.err
	.endif
	move.w #CHAIN_SEG3,d0
	rts
