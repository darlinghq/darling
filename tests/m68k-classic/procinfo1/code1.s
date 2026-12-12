| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the procinfo1 fixture: main. Asks the Process Manager for the application file and the name of its own process. Writes the 32-byte result record to the file "PROCINFO1.result" in the default
| directory, then _ExitToShell.
	.include "procinfo1.inc"
	.text
seg1_start:
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)
	subq.l #2,sp
	pea G_PSN(a5)
	move.w #0x37,-(sp)		| the selector of GetCurrentProcess, on top of the stack
	.word _OSDispatch
	move.w (sp)+,G_RECORD + R_ERR1(a5)
	lea G_INFO(a5),a0
	moveq #14,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #60,G_INFO(a5)		| processInfoLength
	lea G_PNAME(a5),a0
	move.l a0,G_INFO + 4(a5)	| processName
	lea G_SPEC(a5),a0
	move.l a0,G_INFO + 56(a5)	| processAppSpec
	subq.l #2,sp
	pea G_PSN(a5)
	pea G_INFO(a5)
	move.w #0x3A,-(sp)		| GetProcessInformation
	.word _OSDispatch
	move.w (sp)+,G_RECORD + R_ERR2(a5)
	lea G_SPEC + 6(a5),a0
	lea G_RECORD + R_SPEC(a5),a1
	moveq #11,d0
2:	move.b (a0)+,(a1)+
	dbra d0,2b
	lea G_PNAME(a5),a0
	lea G_RECORD + R_NAME(a5),a1
	moveq #11,d0
3:	move.b (a0)+,(a1)+
	dbra d0,3b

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

result_name:	.byte 16
	.ascii "PROCINFO1.result"
