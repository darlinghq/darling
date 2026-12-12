| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the Device Manager fixture devmgr2, a 24-bit application. It calls PBStatusSync and PBKillIOSync (csCode 8 for the status call) for an empty unit and a number that names none
| and writes the result of each (D0 and ioResult) to the file "DEVMGR2.result".
	.include "devmgr2.inc"
	.text
seg1_start:
	.word 0, 1

	.macro CALL trap, refnum, field
	bsr clear_pb
	move.w #\refnum,G_PB + IO_REFNUM(a5)
	move.w #8,G_PB + IO_CSCODE(a5)
	lea G_PB(a5),a0
	.word \trap
	move.w d0,G_RECORD + \field(a5)
	move.w G_PB + IO_RESULT(a5),G_RECORD + \field + 2(a5)
	.endm

main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)

	pea G_QD_THEPORT(a5)
	.word _InitGraf

	move.w #1,G_RECORD + R_STAGE(a5)
	CALL _PBStatusSync, -9, R_C0
	CALL _PBStatusSync, 5, R_C1
	move.w #2,G_RECORD + R_STAGE(a5)
	CALL _PBKillIOSync, -9, R_C2
	CALL _PBKillIOSync, 5, R_C3
	CALL _PBKillIOAsync, -9, R_C4
	CALL _PBControlAsync, 5, R_C5
	move.w #3,G_RECORD + R_STAGE(a5)
	bsr write_result
	.word _ExitToShell

write_result:
	bsr clear_pb
	bsr set_name
	lea G_PB(a5),a0
	.word _HCreate
	tst.w d0
	beq 10f
	cmp.w #DUP_FN_ERR,d0
	bne 20f
10:	bsr clear_pb
	bsr set_name
	move.b #FS_WR_PERM,G_PB + IO_PERMSSN(a5)
	lea G_PB(a5),a0
	.word _HOpen
	tst.w d0
	bne 20f
	lea G_RECORD(a5),a0
	move.l a0,G_PB + IO_BUFFER(a5)
	move.l #RECORD_SIZE,G_PB + IO_REQCOUNT(a5)
	move.w #FS_FROM_START,G_PB + IO_POSMODE(a5)
	clr.l G_PB + IO_POSOFFSET(a5)
	lea G_PB(a5),a0
	.word _Write
	lea G_PB(a5),a0
	.word _Close
20:	rts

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
result_name:	.byte 14
	.ascii "DEVMGR2.result"
