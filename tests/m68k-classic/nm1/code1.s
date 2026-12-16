| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the nm1 fixture: main. Runs the scenes of plan task T7 (a request answered by a Pascal response routine and installed twice, a request with nmResp -1, a request
| of type 0), then writes the 32-byte result record to the file "NM1.result" in the default directory and calls _ExitToShell.
	.include "nm1.inc"
	.text
seg1_start:
	.word 0, 1
main:
	lea ZERO_FROM(a5),a0
	moveq #ZERO_LONGS - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)

	| scene 1: request 1 (type 8, nmStr "Hello", nmResp the routine) is installed twice; the main loop calls TickCount and GetNextEvent until the routine has run, for at most 100 ticks
	move.w #8,G_NM1 + 4(a5)
	lea hello(pc),a0
	move.l a0,G_NM1 + 24(a5)
	lea nm_routine(pc),a0
	move.l a0,G_NM1 + 28(a5)
	lea G_NM1(a5),a0
	.word _NMInstall
	move.w d0,G_RECORD + R_INST1(a5)
	lea G_NM1(a5),a0
	.word _NMInstall
	move.w d0,G_RECORD + R_INST2(a5)
	bsr ticks
	move.l d0,d4
	add.l #100,d4
	move.l d0,d5
1:	bsr event
	tst.w G_COUNT(a5)
	bne 2f
	bsr ticks
	cmp.l d4,d0
	blt 1b
2:	bsr ticks
	sub.l d5,d0
	move.w d0,G_RECORD + R_TICKS(a5)
	move.w G_COUNT(a5),G_RECORD + R_FLAG(a5)
	bsr poll30
	move.w G_COUNT(a5),G_RECORD + R_COUNT(a5)
	lea G_NM1(a5),a0
	cmp.l G_PARAM(a5),a0
	bne 3f
	move.w #1,G_RECORD + R_PARAM(a5)
3:	lea G_NM1(a5),a0
	.word _NMRemove
	move.w d0,G_RECORD + R_REMOVE(a5)

	| scene 2: request 2 has nmResp -1: its notification removes it, so NMRemove is then qErr
	move.w #8,G_NM2 + 4(a5)
	move.l #-1,G_NM2 + 28(a5)
	lea G_NM2(a5),a0
	.word _NMInstall
	move.w d0,G_RECORD + R_INST3(a5)
	bsr poll30
	lea G_NM2(a5),a0
	.word _NMRemove
	move.w d0,G_RECORD + R_QERR(a5)

	| scene 3: request 3 is not of type 8 (qType 0): nmTypErr from both calls
	lea G_NM3(a5),a0
	.word _NMInstall
	move.w d0,G_RECORD + R_TYP1(a5)
	lea G_NM3(a5),a0
	.word _NMRemove
	move.w d0,G_RECORD + R_TYP2(a5)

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
ticks:	| D0 = TickCount
	clr.l -(sp)
	.word _TickCount
	move.l (sp)+,d0
	rts
event:	| GetNextEvent(everyEvent, event); the result is dropped
	clr.w -(sp)
	move.w #-1,-(sp)
	pea G_EVENT(a5)
	.word _GetNextEvent
	addq.w #2,sp
	rts
poll30:	| the event call for 30 ticks
	bsr ticks
	move.l d0,d4
	add.l #30,d4
1:	bsr event
	bsr ticks
	cmp.l d4,d0
	blt 1b
	rts
| the response routine, Pascal: the request is the one parameter; it counts its runs and keeps the parameter (the program's A5 is in CurrentA5)
nm_routine:
	move.l (sp)+,d1
	move.l (sp)+,d0
	move.l CurrentA5,a0
	move.l d0,G_PARAM(a0)
	addq.w #1,G_COUNT(a0)
	move.l d1,a0
	jmp (a0)
result_name:	.byte 10
	.ascii "NM1.result"
hello:	.byte 5
	.ascii "Hello"
