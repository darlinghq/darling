| SPDX-License-Identifier: GPL-3.0-only
| 'CODE' 2 of the CFM-68K fixture: the routines of the second segment. Our own code (conventions as in seg1.s).
	.include "cfm68k.inc"
	.text
seg2_start:
	.word SEG_VERSION, 0
	.long JT_SEG2_VALUE		| A5 offset of this segment's first jump table entry
	.long 1
	.long VEC_TRIPLE		| A5 offset of its first transition vector
	.long 1
	.long 0, 0, 0, 0, 0

| seg2_value, reached through the jump table: calls segment 1's seg1_base through the table and adds SEG2_ADD.
seg2_value:
	.if seg2_value - seg2_start != SEG2_VALUE
	.err
	.endif
	jsr JT_SEG1_BASE + 2(a5)
	add.l #SEG2_ADD,d0
	rts

	.org SEG2_TRIPLE
| LONGINT seg2_triple(LONGINT x), fixed argument, reached through its transition vector: three times its argument.
seg2_triple:
	movea.l (a1),a5			| external entry (RT 2-13)
	move.l 4(sp),d0
	move.l d0,d1
	add.l d0,d0
	add.l d1,d0
	rtd #4
