| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Our own 'dcmp' 128 for header type 8: run-length, pairs of (count, byte). A Pascal procedure (source, destination, working buffer,
| source length).
	.text
	bra.s start
	.word 0
	.ascii "dcmp"
	.word 128, 0
start:
	move.l 16(sp),a0		| source
	move.l 12(sp),a1		| destination
	move.l 4(sp),d1			| length
1:	tst.l d1
	ble.s 3f
	moveq #0,d0
	move.b (a0)+,d0
	move.b (a0)+,d2
	bra.s 5f
2:	move.b d2,(a1)+
5:	dbra d0,2b
	subq.l #2,d1
	bra.s 1b
3:	move.l (sp)+,a0
	lea 16(sp),sp
	jmp (a0)
