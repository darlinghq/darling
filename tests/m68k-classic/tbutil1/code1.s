| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the tbutil1 fixture: main. Calls _DeltaPoint, _SlopeFromAngle, _AngleFromSlope, _LongMul and _Microseconds, writes what they
| answered to the file TBUTIL1.result in the default directory, then _ExitToShell.
	.include "tbutil1.inc"
	.text
seg1_start:
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)
	clr.l -(sp)			| DeltaPoint(ptA = (v 10, h 20), ptB = (v 3, h 4)): LongInt
	move.l #0x000A0014,-(sp)
	move.l #0x00030004,-(sp)
	.word _DeltaPoint
	move.l (sp)+,G_RECORD + R_DELTA(a5)
	clr.l -(sp)			| SlopeFromAngle(45): Fixed
	move.w #45,-(sp)
	.word _SlopeFromAngle
	move.l (sp)+,G_RECORD + R_SLOPE(a5)
	clr.w -(sp)			| AngleFromSlope(-1.0): INTEGER
	move.l #-65536,-(sp)
	.word _AngleFromSlope
	move.w (sp)+,G_RECORD + R_ANGLE(a5)
	move.l #100000,-(sp)		| LongMul(100000, -100000, VAR result: Int64Bit)
	move.l #-100000,-(sp)
	pea G_RECORD + R_LMHI(a5)
	.word _LongMul
	.word _Microseconds		| the count in A0 (high) and D0 (low)
	move.l a0,G_RECORD + R_MICRO_HI(a5)
	move.l d0,G_RECORD + R_MICRO_LO(a5)
	| the result file
	bsr clear_pb
	bsr set_name
	lea G_PB(a5),a0
	.word _HCreate
	tst.w d0
	beq 10f
	cmp.w #DUP_FN_ERR,d0
	bne finish
10:	bsr clear_pb
	bsr set_name
	move.b #FS_WR_PERM,G_PB + IO_PERMSSN(a5)
	lea G_PB(a5),a0
	.word _HOpen
	tst.w d0
	bne finish
	lea G_RECORD(a5),a0
	move.l a0,G_PB + IO_BUFFER(a5)
	move.l #RECORD_SIZE,G_PB + IO_REQCOUNT(a5)
	move.w #FS_FROM_START,G_PB + IO_POSMODE(a5)
	clr.l G_PB + IO_POSOFFSET(a5)
	lea G_PB(a5),a0
	.word _Write
	lea G_PB(a5),a0
	.word _Close
finish:
	.word _ExitToShell

clear_pb:
	lea G_PB(a5),a0
	moveq #PB_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	rts

set_name:
	lea result_name(pc),a0
	move.l a0,G_PB + IO_NAMEPTR(a5)
	rts

	.even

result_name:	.byte 14
	.ascii "TBUTIL1.result"
