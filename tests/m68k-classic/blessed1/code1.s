| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the blessed1 fixture: main. Calls _FlushCodeCache with values in D2 and A2. Writes the 32-byte result record to the file "BLESSED1.result" in the default
| directory, then _ExitToShell.
	.include "blessed1.inc"
	.text
seg1_start:
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)
	bsr clear_pb
	lea G_PB(a5),a0
	move.w #-100,22(a0)		| ioVRefNum: the startup volume
	.word _HGetVInfo
	move.w d0,G_RECORD + R_VINFO_ERR(a5)
	move.l G_PB + 90(a5),d3
	move.l d3,G_RECORD + R_BLESSED(a5)
	bsr clear_pb
	lea G_PB(a5),a0
	move.w #-100,22(a0)
	move.l #0x45524944,28(a0)	| ioWDProcID
	move.l d3,48(a0)		| ioWDDirID
	moveq #SEL_OPEN_WD,d0
	.word _HFSDispatch
	move.w d0,G_RECORD + R_WD_ERR(a5)
	move.w G_PB + 22(a5),G_RECORD + R_WD(a5)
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

result_name:	.byte 15
	.ascii "BLESSED1.result"
