| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| One of 'CODE' 2 to 7 of the segment-loading fixture (assembled with --defsym SEG=n): a routine that returns n, and padding to
| SEG_BYTES, so that the six segments together are a good part of the application's partition.
	.include "lseg1.inc"
	.text
	.word (SEG - 1) * 8, 1
	move.w #SEG,d0
	rts
	.space SEG_BYTES - 8
