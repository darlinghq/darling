| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 2 of the dcmp1 fixture, stored compressed
	.text
	.word 8, 1
	move.l #0x53454732,d0		| 'SEG2'
	rts
