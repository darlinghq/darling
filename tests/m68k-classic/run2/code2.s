| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 2 of the run-loop fixture: one routine, loaded by _LoadSeg when segment 1 calls it through the jump table.
	.include "run2.inc"
	.text
seg2_start:
	.word JT_FIRST_SEG2, 1
value:
	move.w #SEG2_VALUE,d0
	rts
