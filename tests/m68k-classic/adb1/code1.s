| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the adb1 fixture: main. Calls _FlushCodeCache with values in D2 and A2. Writes the 32-byte result record to the file "ADB1.result" in the default
| directory, then _ExitToShell.
	.include "adb1.inc"
	.text
seg1_start:
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)
	.word _CountADBs
	move.w d0,G_RECORD + R_COUNT(a5)
	lea G_BLOCK(a5),a0
	moveq #1,d0
	.word _GetIndADB
	move.w d0,G_RECORD + R_ADDR1(a5)
	move.b G_BLOCK + 1(a5),G_RECORD + R_ORIG1(a5)
	lea G_BLOCK(a5),a0
	moveq #99,d0
	.word _GetIndADB
	move.w d0,G_RECORD + R_ADDR9(a5)
	lea G_BLOCK(a5),a0
	move.w G_RECORD + R_ADDR1(a5),d0
	.word _GetADBInfo
	move.w d0,G_RECORD + R_INFO(a5)
	lea G_BLOCK(a5),a0
	moveq #15,d0
	.word _GetADBInfo
	move.w d0,G_RECORD + R_INFO_BAD(a5)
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

result_name:	.byte 11
	.ascii "ADB1.result"
