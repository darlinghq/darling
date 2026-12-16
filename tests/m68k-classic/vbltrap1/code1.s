| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the vbltrap1 fixture: main. Installs a VBL task whose routine calls a trap, counts its runs over about 30 ticks, removes it and counts again. Writes the 32-byte result record to the file "VBT1.result" in the default
| directory, then _ExitToShell.
	.include "vbltrap1.inc"
	.text
seg1_start:
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)
	clr.w G_COUNT(a5)
	lea G_TASK(a5),a0
	moveq #13,d0
1:	clr.b (a0)+
	dbra d0,1b
	move.w #1,G_TASK + 4(a5)	| qType = vType
	lea vbl_routine(pc),a0
	move.l a0,G_TASK + 6(a5)	| vblAddr
	move.w #2,G_TASK + 10(a5)	| vblCount
	lea G_TASK(a5),a0
	move.l a0,G_RECORD + R_TASK(a5)
	.word _VInstall
	move.w d0,G_RECORD + R_ERR1(a5)
	bsr wait30
	move.w G_COUNT(a5),G_RECORD + R_RUNS(a5)
	move.l G_A0(a5),G_RECORD + R_A0(a5)
	lea G_TASK(a5),a0
	.word _VRemove
	move.w d0,G_RECORD + R_ERR2(a5)
	move.w G_COUNT(a5),d3
	bsr wait30
	move.w G_COUNT(a5),d0
	sub.w d3,d0
	move.w d0,G_RECORD + R_RUNS2(a5)
	lea G_TASK(a5),a0
	.word _VRemove
	move.w d0,G_RECORD + R_ERR3(a5)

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
| the task: A0 = the task; the program's A5 is in CurrentA5; the count is reloaded for the next run
vbl_routine:
	move.l CurrentA5,a1
	addq.w #1,G_COUNT(a1)
	move.l a0,G_A0(a1)
	move.w #2,10(a0)
	.word _FlushCodeCache	| a trap from the routine, which runs on a thread of its own: the trap reads its return address from that thread's stack
	rts
result_name:	.byte 11
	.ascii "VBT1.result"
