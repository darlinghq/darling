| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the unloadseg1 fixture: calls into segment 2, then UnloadSeg with addresses that are no jump table entry's (a block of the heap,
| NIL, the middle of an entry), calls the segment again and writes the record to "UNLOADSEG1.result".
	.include "unloadseg1.inc"
	.text
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)
	jsr JT_OFFSET + 8 + 2(a5)
	move.l d0,G_RECORD + R_SEG(a5)

	moveq #16,d0
	.word _NewPtr
	move.l a0,-(sp)
	.word _UnloadSeg
	addq.l #1,G_RECORD + R_STEPS(a5)
	clr.l -(sp)
	.word _UnloadSeg
	addq.l #1,G_RECORD + R_STEPS(a5)
	pea JT_OFFSET + 8 + 4(a5)
	.word _UnloadSeg
	addq.l #1,G_RECORD + R_STEPS(a5)

	jsr JT_OFFSET + 8 + 2(a5)
	move.l d0,G_RECORD + R_AGAIN(a5)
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
result_name:	.byte 17
	.ascii "UNLOADSEG1.result"
