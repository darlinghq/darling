| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the drvq1 fixture: the global DrvQHdr names the drive queue (Inside Macintosh: Files, "The Drive Queue"), whose first element
| describes a volume: the queue element's type is 1 (the size is in two words), and it has a drive number and a size. Writes the result record to the file "DRVQ1.result" and calls _ExitToShell.
	.include "drvq1.inc"
	.text
seg1_start:
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)

	move.l LM_DRVQHDR + 2,a0		| qHead
	move.l a0,G_RECORD + R_HEAD(a5)
	move.l LM_DRVQHDR + 6,G_RECORD + R_TAIL(a5)
	move.l a0,d0
	beq 2f
	move.w 4(a0),G_RECORD + R_QTYPE(a5)
	move.w 6(a0),G_RECORD + R_DRIVE(a5)
	move.w 8(a0),G_RECORD + R_REFNUM(a5)
	move.w 10(a0),G_RECORD + R_FSID(a5)
	move.l 12(a0),G_RECORD + R_SIZE(a5)
2:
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
result_name:	.byte 12
	.ascii "DRVQ1.result"

title:	.byte 1
	.ascii "T"
	.even
