| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the volume information fixture vinfo1. PBGetVInfo (the call without the H) fills a 64-byte parameter block; the program puts it in front of
| other data, as a program does that keeps the block in a stack frame, and checks that the call leaves everything after the 64 bytes alone. Results go to
| the file "VINFO1.result".
	.include "vinfo1.inc"
	.text
seg1_start:
	.word 0, 1

main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)

	pea G_QD_THEPORT(a5)
	.word _InitGraf

	| the default volume
	move.w #1,G_RECORD + R_STAGE(a5)
	moveq #0,d3
	lea G_RECORD + R_A(a5),a2
	bsr do_case

	| the first volume by index
	move.w #2,G_RECORD + R_STAGE(a5)
	moveq #1,d3
	lea G_RECORD + R_B(a5),a2
	bsr do_case
	moveq #0,d0
	move.b G_NAME(a5),d0
	move.w d0,G_RECORD + R_NAME_B(a5)

	move.w #3,G_RECORD + R_STAGE(a5)
	bsr write_result
	.word _ExitToShell

| do_case: d3 = ioVolIndex, a2 = where the 12 result bytes go. A parameter block of 64 bytes, zero, with a name buffer, then the guard bytes.
do_case:
	lea G_PB(a5),a0
	moveq #64 / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	moveq #GUARD_SIZE - 1,d0
2:	move.b #GUARD_FILL,(a0)+
	dbra d0,2b
	lea G_NAME(a5),a0
	moveq #64 / 4 - 1,d0
3:	clr.l (a0)+
	dbra d0,3b
	lea G_NAME(a5),a0
	move.l a0,G_PB + IO_NAMEPTR(a5)
	move.w d3,G_PB + IO_VOLINDEX(a5)
	lea G_PB(a5),a0
	.word _GetVInfo
	move.w d0,(a2)
	| the guard bytes that are not as they were
	lea G_GUARD(a5),a0
	moveq #0,d1
	moveq #GUARD_SIZE - 1,d0
4:	cmp.b #GUARD_FILL,(a0)+
	beq.s 5f
	addq.w #1,d1
5:	dbra d0,4b
	move.w d1,2(a2)
	move.w G_PB + IO_VREFNUM(a5),4(a2)
	move.l G_PB + IO_ALBLKSIZ(a5),6(a2)
	move.w G_PB + IO_NMALBLKS(a5),10(a2)
	rts

write_result:
	bsr clear_hpb
	bsr set_name
	lea G_HPB(a5),a0
	.word _HCreate
	tst.w d0
	beq 10f
	cmp.w #DUP_FN_ERR,d0
	bne 20f
10:	bsr clear_hpb
	bsr set_name
	move.b #FS_WR_PERM,G_HPB + IO_PERMSSN(a5)
	lea G_HPB(a5),a0
	.word _HOpen
	tst.w d0
	bne 20f
	lea G_RECORD(a5),a0
	move.l a0,G_HPB + IO_BUFFER(a5)
	move.l #RECORD_SIZE,G_HPB + IO_REQCOUNT(a5)
	move.w #FS_FROM_START,G_HPB + IO_POSMODE(a5)
	clr.l G_HPB + IO_POSOFFSET(a5)
	lea G_HPB(a5),a0
	.word _Write
	lea G_HPB(a5),a0
	.word _Close
20:	rts

clear_hpb:
	lea G_HPB(a5),a0
	moveq #PB_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	rts

set_name:
	lea result_name(pc),a0
	move.l a0,G_HPB + IO_NAMEPTR(a5)
	rts

	.even
result_name:	.byte 13
	.ascii "VINFO1.result"
