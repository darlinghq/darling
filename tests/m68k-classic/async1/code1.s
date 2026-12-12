| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the async1 fixture: main. Makes an asynchronous File Manager call with a completion routine, and one without. Writes the 32-byte result record to the file "ASYNC1.result" in the default
| directory, then _ExitToShell.
	.include "async1.inc"
	.text
seg1_start:
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)
	| PBGetFInfoAsync on the program's own file, with a completion routine
	lea G_PB2(a5),a0
	moveq #PB_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	lea own_name(pc),a0
	move.l a0,G_PB2 + IO_NAMEPTR(a5)
	lea completion(pc),a0
	move.l a0,G_PB2 + 12(a5)
	move.w #1,G_PB2 + 16(a5)	| inProgress
	lea G_PB2(a5),a0
	move.l a0,G_RECORD + R_PBADDR(a5)
	.word _GetFInfoAsync
	move.w d0,G_RECORD + R_TRAP(a5)
	move.w G_PB2 + 16(a5),G_RECORD + R_IORESULT(a5)
	| the same with no completion routine
	clr.l G_PB2 + 12(a5)
	move.w #1,G_PB2 + 16(a5)
	lea G_PB2(a5),a0
	.word _GetFInfoAsync
	move.w G_PB2 + 16(a5),G_RECORD + R_NOCOMP(a5)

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
own_name:	.byte 6
	.ascii "async1"
	.even
| the completion routine: A0 the parameter block, D0 the result; it runs without the program's A5, which it finds in CurrentA5
completion:
	move.l CurrentA5,a1
	addq.w #1,G_RECORD + R_CALLS(a1)
	move.w d0,G_RECORD + R_D0(a1)
	move.l a0,G_RECORD + R_A0(a1)
	rts
result_name:	.byte 13
	.ascii "ASYNC1.result"
