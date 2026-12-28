| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Our own 'dcmp' 129 for header type 9: copies the source, each byte exclusive-ored with the first parameter byte of the header. A Pascal
| procedure (source length, source, destination, header).
	.text
	bra.s start
	.word 0
	.ascii "dcmp"
	.word 129, 0
start:
	move.l 4(sp),a2			| header
	move.l 8(sp),a1			| destination
	move.l 12(sp),a0		| source
	move.l 16(sp),d1		| length
	move.b 14(a2),d2
	bra.s 2f
1:	move.b (a0)+,d0
	eor.b d2,d0
	move.b d0,(a1)+
2:	subq.l #1,d1
	bpl.s 1b
	move.l (sp)+,a0
	lea 16(sp),sp
	jmp (a0)
