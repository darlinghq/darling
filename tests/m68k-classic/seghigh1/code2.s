| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 2 of the segment-placement fixture: a routine that returns its own address in D0, and padding to SEG_BYTES. Its resource has
| the purgeable attribute only (resLocked clear), so it comes in unlocked.
	.include "seghigh1.inc"
	.text
	.word 8, 1			| the first jump table entry of the segment (entry 1), one entry
routine:
	lea routine(pc),a0
	move.l a0,d0
	rts
	.space SEG_BYTES - 10
