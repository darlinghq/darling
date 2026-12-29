| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the vsize1 fixture: asks PBHGetVInfo for the first volume (the startup volume) and writes what it says to VSIZE1.result.
	.include "vsize1.inc"
	.text
seg1_start:
	.word 0, 1
main:
	bsr clear_pb
	move.w #1,G_PB + IO_VOLINDEX(a5)
	lea G_PB(a5),a0
	.word _HGetVInfo
	move.l #0x56535A31,G_RECORD(a5)
	move.w d0,G_RECORD + 4(a5)
	move.w G_PB + IO_VNMALBLKS(a5),G_RECORD + 6(a5)
	move.l G_PB + IO_VALBLKSIZ(a5),G_RECORD + 8(a5)
	move.w G_PB + IO_VFRBLK(a5),G_RECORD + 12(a5)

	bsr clear_pb
	bsr set_name
	lea G_PB(a5),a0
	.word _HCreate
	bsr clear_pb
	bsr set_name
	move.b #3,G_PB + IO_PERMSSN(a5)
	lea G_PB(a5),a0
	.word _HOpen
	tst.w d0
	bne 1f
	lea G_RECORD(a5),a0
	move.l a0,G_PB + IO_BUFFER(a5)
	move.l #RECORD_SIZE,G_PB + IO_REQCOUNT(a5)
	lea G_PB(a5),a0
	.word _Write
	lea G_PB(a5),a0
	.word _Close
1:	.word _ExitToShell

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
result_name:	.byte 13
	.ascii "VSIZE1.result"
	.even
