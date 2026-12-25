| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the slotint1 fixture: main. Asks and sets the default video device, installs a slot interrupt element (SIntInstall), counts the runs of its
| routine over about 30 ticks, removes it and counts again. Writes the 32-byte result record to the file "SIN1.result" in the default
| directory, then _ExitToShell.
	.include "slotint1.inc"
	.text
seg1_start:
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)
	| the default video device: as it starts, then after it was set
	move.w #0x5A5A,G_VIDEO(a5)
	lea G_VIDEO(a5),a0
	.word _GetVideoDefault
	move.w G_VIDEO(a5),G_RECORD + R_VIDEO1(a5)
	move.w #SLOT * 256 + 0x80,G_VIDEO(a5)
	lea G_VIDEO(a5),a0
	.word _SetVideoDefault
	move.w #0x5A5A,G_VIDEO(a5)
	lea G_VIDEO(a5),a0
	.word _GetVideoDefault
	move.w G_VIDEO(a5),G_RECORD + R_VIDEO2(a5)
	| the slot interrupt element: sqType, sqPrio, sqAddr, sqParm = A5
	clr.w G_COUNT(a5)
	clr.l G_A1(a5)
	lea G_ELEM(a5),a0
	clr.l (a0)
	move.w #SIQ_TYPE,4(a0)
	move.w #1,6(a0)
	lea sint_routine(pc),a1
	move.l a1,8(a0)
	move.l a5,12(a0)
	move.l a5,G_RECORD + R_PARM(a5)
	moveq #SLOT,d0
	.word _SIntInstall
	move.w d0,G_RECORD + R_ERR1(a5)
	bsr wait30
	move.w G_COUNT(a5),G_RECORD + R_RUNS(a5)
	move.l G_A1(a5),G_RECORD + R_A1(a5)
	lea G_ELEM(a5),a0
	moveq #SLOT,d0
	.word _SIntRemove
	move.w d0,G_RECORD + R_ERR2(a5)
	move.w G_COUNT(a5),d3
	bsr wait30
	move.w G_COUNT(a5),d0
	sub.w d3,d0
	move.w d0,G_RECORD + R_RUNS2(a5)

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
wait30:
	clr.l -(sp)
	.word _TickCount
	move.l (sp)+,d4
	add.l #30,d4
1:	clr.l -(sp)
	.word _TickCount
	move.l (sp)+,d0
	cmp.l d4,d0
	blt 1b
	rts
| the interrupt routine: A1 = sqParm, the program's A5; D0 nonzero says the interrupt was serviced
sint_routine:
	addq.w #1,G_COUNT(a1)
	move.l a1,G_A1(a1)
	moveq #1,d0
	rts
result_name:	.byte 11
	.ascii "SIN1.result"
