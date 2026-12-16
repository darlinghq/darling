| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the tm1 fixture: main. Runs the scenes of plan task T6 (a task that primes itself, a removed task, a task with no routine, a task behind a masked SR, a VBL
| task beside task 1), then writes the 32-byte result record to the file "TM1.result" in the default directory and calls _ExitToShell.
	.include "tm1.inc"
	.text
seg1_start:
	.word 0, 1
main:
	lea ZERO_FROM(a5),a0		| the counters, the tasks and the record
	moveq #ZERO_LONGS - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)
	| scene 1: task 1 primes itself 5 times; a VBL task runs beside it
	move.w #1,G_VBLT + 4(a5)	| qType = vType
	lea vbl_routine(pc),a0
	move.l a0,G_VBLT + 6(a5)	| vblAddr
	move.w #1,G_VBLT + 10(a5)	| vblCount
	lea G_VBLT(a5),a0
	.word _VInstall
	lea G_T1(a5),a0
	lea tm1_routine(pc),a1
	move.l a1,6(a0)			| tmAddr
	move.l a0,G_RECORD + R_TASK(a5)
	.word _InsTime
	lea G_T1(a5),a0
	moveq #20,d0
	.word _PrimeTime
	bsr wait30
	move.w G_C1(a5),G_RECORD + R_RUNS(a5)
	move.w G_T1 + 4(a5),G_RECORD + R_QTYPE1(a5)
	move.l G_A1(a5),G_RECORD + R_A1(a5)
	lea G_VBLT(a5),a0
	.word _VRemove
	move.w G_VRUNS(a5),G_RECORD + R_VRUNS(a5)
	move.w G_VIOL(a5),G_RECORD + R_VIOL(a5)
	| scene 2: task 2 is primed for 500 ms and removed at once: it never runs, and tmCount holds the remaining time
	lea G_T2(a5),a0
	lea tm2_routine(pc),a1
	move.l a1,6(a0)
	.word _InsTime
	lea G_T2(a5),a0
	move.l #500,d0
	.word _PrimeTime
	lea G_T2(a5),a0
	.word _RmvTime
	move.l G_T2 + 10(a5),G_RECORD + R_COUNT2(a5)
	bsr wait30
	bsr wait30
	move.w G_C2(a5),G_RECORD + R_RUNS2(a5)
	| scene 3: a task with no routine (tmAddr NIL) expires, and bit 15 of qType, set when it is primed (and garbage before InsTime), is clear again
	move.w #0x8000,G_T3 + 4(a5)
	lea G_T3(a5),a0
	.word _InsTime
	lea G_T3(a5),a0
	moveq #1,d0
	.word _PrimeTime
	bsr wait30
	move.w G_T3 + 4(a5),G_RECORD + R_QTYPE3(a5)
	| scene 4: task 4, 5 ms, behind a masked SR: it runs only after the mask is cleared; the loop lasts 2 ticks (33 ms) behind the mask.
	lea G_T4(a5),a0
	lea tm4_routine(pc),a1
	move.l a1,6(a0)
	.word _InsTime
	move.w #0x2700,sr
	lea G_T4(a5),a0
	moveq #5,d0
	.word _PrimeTime
	move.w #0x2700,sr
	bsr ticks
	move.l d0,d4
	move.l #2000000,d3		| a guard: R_TICKS4 stays under 2 if the ticks do not pass
1:	bsr ticks
	sub.l d4,d0
	cmp.l #2,d0
	bge 2f
	subq.l #1,d3
	bne 1b
2:	move.w d0,G_RECORD + R_TICKS4(a5)
	move.w G_C4(a5),G_RECORD + R_MASKED(a5)
	move.w #0x2000,sr
	bsr wait30
	move.w G_C4(a5),G_RECORD + R_UNMASKED(a5)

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
ticks:	clr.l -(sp)
	.word _TickCount
	move.l (sp)+,d0
	rts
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

| task 1: A1 = the task; the program's A5 is in CurrentA5; the routine primes itself again until it has run 6 times
tm1_routine:
	move.l a5,-(sp)
	move.l CurrentA5,a5
	move.l a1,G_A1(a5)
	addq.w #1,G_C1(a5)
	cmp.w #6,G_C1(a5)
	bhs 1f
	move.w #1,G_IN(a5)
	move.l a1,a0
	moveq #20,d0
	.word _PrimeTime
	clr.w G_IN(a5)
1:	move.l (sp)+,a5
	rts
tm2_routine:
	move.l CurrentA5,a0
	addq.w #1,G_C2(a0)
	rts
tm4_routine:
	move.l CurrentA5,a0
	addq.w #1,G_C4(a0)
	rts
| the VBL task: A0 = the task; it counts its runs, and those that find task 1's routine inside PrimeTime
vbl_routine:
	move.l CurrentA5,a1
	addq.w #1,G_VRUNS(a1)
	tst.w G_IN(a1)
	beq 1f
	addq.w #1,G_VIOL(a1)
1:	move.w #1,10(a0)
	rts
result_name:	.byte 10
	.ascii "TM1.result"
