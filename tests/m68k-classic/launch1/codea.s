| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the launch1 fixture: main. Starts launch1b with _Launch in the extended block (launchContinue set), then asks the old form for a name that
| is not there, writes the result record to LAUNCH1.result, and last starts launch1b in the old form, which ends this program when it succeeds:
| if the call returns, the file LAUNCH1.after is made. Then _ExitToShell.
	.include "launch1.inc"
	.text
seg1_start:
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)
	| the default volume and directory
	bsr clear_pb
	lea G_PB(a5),a0
	.word _HGetVol
	move.w d0,G_RECORD + R_VOL_ERR(a5)
	| the FSSpec of launch1b in it
	lea G_SPEC(a5),a0
	moveq #72 / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.w G_PB + IO_VREFNUM(a5),G_SPEC(a5)
	move.l G_PB + IO_DIRID(a5),G_SPEC + 2(a5)
	lea name_b(pc),a0
	lea G_SPEC + 6(a5),a1
	moveq #0,d0
	move.b (a0),d0
2:	move.b (a0)+,(a1)+
	dbra d0,2b
	| the extended block
	lea G_BLK(a5),a0
	moveq #48 / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.w #EXTENDED_BLOCK,G_BLK + 6(a5)
	move.l #EXTENDED_LENGTH,G_BLK + 8(a5)
	move.w #LAUNCH_CONTINUE,G_BLK + 14(a5)
	lea G_SPEC(a5),a0
	move.l a0,G_BLK + 16(a5)
	lea G_BLK(a5),a0
	.word _Launch
	move.w d0,G_RECORD + R_ERR1(a5)
	move.l G_BLK + 24(a5),G_RECORD + R_PSN(a5)
	| the old form, a name that is not there
	lea name_missing(pc),a0
	move.l a0,G_OLD(a5)
	clr.w G_OLD + 4(a5)
	lea G_OLD(a5),a0
	.word _Launch
	move.w d0,G_RECORD + R_MISSING(a5)
	| the result file
	bsr clear_pb
	lea result_name(pc),a0
	move.l a0,G_PB + IO_NAMEPTR(a5)
	lea G_PB(a5),a0
	.word _HCreate
	tst.w d0
	beq 10f
	cmp.w #DUP_FN_ERR,d0
	bne launch_last
10:	bsr clear_pb
	lea result_name(pc),a0
	move.l a0,G_PB + IO_NAMEPTR(a5)
	move.b #FS_WR_PERM,G_PB + IO_PERMSSN(a5)
	lea G_PB(a5),a0
	.word _HOpen
	tst.w d0
	bne launch_last
	lea G_RECORD(a5),a0
	move.l a0,G_PB + IO_BUFFER(a5)
	move.l #RECORD_SIZE,G_PB + IO_REQCOUNT(a5)
	move.w #FS_FROM_START,G_PB + IO_POSMODE(a5)
	clr.l G_PB + IO_POSOFFSET(a5)
	lea G_PB(a5),a0
	.word _Write
	lea G_PB(a5),a0
	.word _Close
launch_last:
	| the old form, launch1b: this program ends when the call succeeds
	lea name_b(pc),a0
	move.l a0,G_OLD(a5)
	lea G_OLD(a5),a0
	.word _Launch
	bsr clear_pb
	lea after_name(pc),a0
	move.l a0,G_PB + IO_NAMEPTR(a5)
	lea G_PB(a5),a0
	.word _HCreate
	.word _ExitToShell

clear_pb:
	lea G_PB(a5),a0
	moveq #PB_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	rts

	.even

name_b:		.byte 8
	.ascii "launch1b"
name_missing:	.byte 9
	.ascii "nosuchapp"
result_name:	.byte 14
	.ascii "LAUNCH1.result"
after_name:	.byte 13
	.ascii "LAUNCH1.after"
