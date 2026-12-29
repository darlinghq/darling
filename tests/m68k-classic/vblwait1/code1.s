| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the vblwait1 fixture: main. Installs a VBL task whose routine counts its runs and makes a trap (FixRatio), then waits in a loop that
| makes no trap until the routine has run RUNS_WANTED times (or the loop has gone round SPIN_LIMIT times), removes the task and writes the
| 32-byte result record to the file "VBW1.result" in the default directory, then _ExitToShell.
	.include "vblwait1.inc"
	.text
seg1_start:
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)
	| the task: qLink, qType, vblAddr, vblCount, vblPhase, and the application's A5 for the routine
	clr.w G_COUNT(a5)
	lea G_TASK(a5),a0
	clr.l (a0)
	move.w #V_TYPE,4(a0)
	lea vbl_routine(pc),a1
	move.l a1,VBL_ADDR(a0)
	move.w #1,VBL_COUNT(a0)
	clr.w VBL_PHASE(a0)
	move.l a5,VBL_A5(a0)
	.word _VInstall
	move.w d0,G_RECORD + R_ERR1(a5)
	clr.l -(sp)
	.word _TickCount
	move.l (sp)+,d4
	| the wait: no trap in it, as a program that waits for the next frame on a counter of its VBL task
	move.l #SPIN_LIMIT,d1
2:	cmp.w #RUNS_WANTED,G_COUNT(a5)
	bhs 3f
	subq.l #1,d1
	bne 2b
3:	move.l d1,G_RECORD + R_LEFT(a5)
	clr.l -(sp)
	.word _TickCount
	move.l (sp)+,d0
	sub.l d4,d0
	move.l d0,G_RECORD + R_TICKS(a5)
	move.w G_COUNT(a5),G_RECORD + R_RUNS(a5)
	lea G_TASK(a5),a0
	.word _VRemove
	move.w d0,G_RECORD + R_ERR2(a5)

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
| the task's routine: A0 = the task. It runs again at the next tick (vblCount 1), counts the run and makes a trap: FixRatio(1, 2)
vbl_routine:
	move.l VBL_A5(a0),a1
	move.w #1,VBL_COUNT(a0)
	addq.w #1,G_COUNT(a1)
	move.l a1,-(sp)
	clr.l -(sp)
	move.w #1,-(sp)
	move.w #2,-(sp)
	.word _FixRatio
	move.l (sp)+,d0
	move.l (sp)+,a1
	move.l d0,G_RECORD + R_RATIO(a1)
	rts
result_name:	.byte 11
	.ascii "VBW1.result"
