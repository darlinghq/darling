| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| One of 'CODE' 2 to 7 of the segment-loading fixture (assembled with --defsym SEG=n): a routine that calls UnloadSeg for its own segment, goes on and returns n, and padding to
| SEG_BYTES, so that the six segments together are a good part of the application's partition.
	.include "lseg4.inc"
	.text
	.word (SEG - 1) * 8, 1
	pea JT_OFFSET + 2 + 8 * (SEG - 1)(a5)	| the routine's own jump table entry
	.word _UnloadSeg
	move.w #SEG,d0
	rts
	.space SEG_BYTES - 16
