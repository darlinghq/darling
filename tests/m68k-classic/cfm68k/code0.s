| SPDX-License-Identifier: GPL-3.0-only
| 'CODE' 0 of the CFM-68K fixture (RT Figure 9-4, RT 9-7): the four size longs and one start-up jump table entry, which
| loads segment 6 under MPW (MOVE.W #6,-(SP), _LoadSeg). It holds no jump table of the application, which is in the
| container's data section. Nothing here ever runs: CFM launches the fragment directly (RT 9-8). The same entry is the
| classic-format entry of the jump table (Figure 9-2).
	.include "cfm68k.inc"
	.text
	.long ABOVE_A5			| above-A5 size (CF6: the whole A5 world above A5)
	.long BELOW_A5			| below-A5 size, the same as rseg 0's field at $34 (CG7)
	.long JT_ENTRY			| jump table size: the start-up entry
	.long JT_OFF			| jump table offset
	.word 0x0004
	move.w #6,-(sp)
	.word _LoadSeg
