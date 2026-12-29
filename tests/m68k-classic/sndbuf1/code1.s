| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the sndbuf1 fixture: main. A VBL task fills the main sound buffer (SoundBase) with a new sample value every tick, as a program
| that plays through the hardware does: the values that the hardware gives out are the task's, each once and in order. The task is installed,
| removed and installed again at once, then its runs in 60 ticks are counted; it goes on for 3 seconds more for a recording. Writes the
| 32-byte result record to the file "SNB1.result" in the default directory, then _ExitToShell.
	.include "sndbuf1.inc"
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
	move.w #1,G_TASK + 10(a5)	| vblCount
	lea G_TASK(a5),a0
	.word _VInstall
	lea G_TASK(a5),a0
	.word _VRemove
	lea G_TASK(a5),a0
	.word _VInstall
	move.w d0,G_RECORD + R_ERR1(a5)
	move.w G_COUNT(a5),d3
	moveq #60,d1
	bsr wait
	move.w G_COUNT(a5),d0
	sub.w d3,d0
	move.w d0,G_RECORD + R_RUNS(a5)
	move.w #180,d1
	bsr wait
	lea G_TASK(a5),a0
	.word _VRemove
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
| waits d1 ticks
wait:
	clr.l -(sp)
	.word _TickCount
	move.l (sp)+,d4
	ext.l d1
	add.l d1,d4
1:	clr.l -(sp)
	.word _TickCount
	move.l (sp)+,d0
	cmp.l d4,d0
	blt 1b
	rts
| the task: A0 = the task. The next of the values 0x40..0xBF goes into the high byte of each of the buffer's 370 words
vbl_routine:
	move.l CurrentA5,a1
	addq.w #1,G_COUNT(a1)
	move.w G_COUNT(a1),d0
	and.w #0x7F,d0
	add.w #0x40,d0
	move.w #1,10(a0)
	move.l SoundBase,a0
	move.w #370 - 1,d1
1:	move.b d0,(a0)
	addq.l #2,a0
	dbra d1,1b
	rts
result_name:	.byte 11
	.ascii "SNB1.result"
