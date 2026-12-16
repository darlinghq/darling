| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 2 of the rsrchook1 fixture: one routine, which gives 'SEG2'. The resource holds these bytes with every bit flipped: the routine in
| the $A0FC vector flips them back as it loads the segment.
	.include "rsrchook1.inc"
	.text
	.word 8, 1
	move.l #0x53454732,d0
	rts
