| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the vblremove1 fixture: main. A VBL task that sets its vblCount to 1 each time it runs is removed from the queue and installed again, many times
| and at any moment of the tick, the way a program suspends its animation. The Vertical Retrace Manager decrements vblCount and calls the task when the
| count gets to 0 in the same interrupt (Inside Macintosh: Processes, "Vertical Retrace Manager"), so the program never finds a count of 0 in the removed
| task, and the task runs again when it is installed again. Writes the result record to the file "VBR1.result" in the default directory, then _ExitToShell.
	.include "vblremove1.inc"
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
	move.w #1,G_TASK + 10(a5)	| vblCount: from here on the routine alone writes it, and it writes 1
	lea G_TASK2(a5),a0
	moveq #13,d0
1:	clr.b (a0)+
	dbra d0,1b
	move.w #1,G_TASK2 + 4(a5)
	lea G_TASK(a5),a0
	move.l a0,d0
	or.l #TASK_FLAG,d0		| with 24-bit addressing the high byte is free for the program's flags
	move.l d0,G_PASSED(a5)
	clr.l -(sp)
	.word _TickCount
	move.l (sp)+,d5
	add.l #120,d5
	moveq #0,d6
loop:
	move.l G_PASSED(a5),a0
	.word _VInstall
	or.w d0,G_RECORD + R_ERR(a5)
	| time without a trap, 1 to 8 times 2000 turns, so that the tick comes while the program computes
	addq.w #1,d6
	move.w d6,d1
	and.w #7,d1
1:	move.w #1999,d0
2:	dbra d0,2b
	dbra d1,1b
	move.l G_PASSED(a5),a0
	.word _VRemove
	or.w d0,G_RECORD + R_ERR(a5)
	addq.w #1,G_RECORD + R_LOOPS(a5)
	tst.w G_TASK + 10(a5)
	bne 3f
	addq.w #1,G_RECORD + R_ZERO(a5)
3:	clr.l -(sp)
	.word _TickCount
	move.l (sp)+,d0
	cmp.l d5,d0
	blt loop
	move.w G_COUNT(a5),G_RECORD + R_RUNS(a5)

	move.l G_PASSED(a5),a0
	.word _VInstall
	or.w d0,G_RECORD + R_ERR(a5)
	lea G_TASK2(a5),a0
	.word _VInstall
	or.w d0,G_RECORD + R_ERR(a5)
	| the queue is in low memory, where a program can walk it, and it holds the addresses as they were passed
	move.l VBLQueue + 2,a1		| the system's element is the head; the program's first task is its successor
	move.l G_PASSED(a5),d0
	cmp.l (a1),d0
	beq 4f
	or.w #1,G_RECORD + R_QUEUE(a5)
4:	lea G_TASK2(a5),a0
	cmp.l VBLQueue + 6,a0
	beq 5f
	or.w #2,G_RECORD + R_QUEUE(a5)
5:	cmp.l G_TASK(a5),a0		| qLink
	beq 7f
	or.w #8,G_RECORD + R_QUEUE(a5)
7:	move.w G_COUNT(a5),d3
	bsr wait30
	move.w G_COUNT(a5),d0
	sub.w d3,d0
	move.w d0,G_RECORD + R_AGAIN(a5)
	move.l G_A0(a5),d0
	cmp.l G_PASSED(a5),d0		| the task gets the address in A0 as it was passed
	beq 8f
	or.w #16,G_RECORD + R_QUEUE(a5)
8:	lea G_TASK(a5),a0		| without the flag byte: the same task
	.word _VRemove
	or.w d0,G_RECORD + R_ERR(a5)
	lea G_TASK2(a5),a0
	.word _VRemove
	or.w d0,G_RECORD + R_ERR(a5)
	move.l VBLQueue + 2,d0		| only the system's element is left
	beq 9f
	move.l d0,a1
	tst.l (a1)
	beq 6f
9:
	or.w #4,G_RECORD + R_QUEUE(a5)
6:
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
	move.w #1,10(a0)
	rts
result_name:	.byte 11
	.ascii "VBR1.result"
