| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the fcb1 fixture: main. Opens the file "fcbdata.bin" of the default directory (the harness made it, 10 bytes) with _HOpen, reads the
| file control block of the open file from the table that the low-memory global FCBSPtr points to (Inside Macintosh: Files, "File Control
| Blocks": at the reference number, after a first word that is the table's length), follows fcbVPtr to a volume control block of the queue
| VCBQHdr heads, closes the file and reads the block again, then writes the 46-byte result record to "FCB1.result" and calls _ExitToShell.
	.include "fcb1.inc"
	.text
seg1_start:
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)
	pea G_QD_THEPORT(a5)
	.word _InitGraf
	| the file
	bsr clear_pb2
	lea data_name(pc),a0
	move.l a0,G_PB2 + IO_NAMEPTR(a5)
	move.b #FS_RD_PERM,G_PB2 + IO_PERMSSN(a5)
	lea G_PB2(a5),a0
	.word _HOpen
	tst.w d0
	bne 9f
	move.w G_PB2 + IO_REFNUM(a5),G_RECORD + R_REF(a5)
	bsr read_block
	move.l d1,G_RECORD + R_FLNM(a5)
	move.l 8(a0),G_RECORD + R_EOF(a5)
	move.l 20(a0),d2
	move.l d2,G_RECORD + R_VPTR(a5)
	move.l 58(a0),G_RECORD + R_DIRID(a5)
	move.l 62(a0),G_RECORD + R_NAME(a5)
	movea.l LM_FCBSPTR,a1
	move.w (a1),G_RECORD + R_LENGTH(a5)
	move.l LM_VCBQHDR + 2,G_RECORD + R_QHEAD(a5)
	move.l LM_DEFVCB,G_RECORD + R_DEFVCB(a5)
	movea.l d2,a1
	move.w 8(a1),G_RECORD + R_VSIG(a5)
	lea G_PB2(a5),a0
	.word _Close
	bsr read_block
	move.l d1,G_RECORD + R_AFTER(a5)
	move.l LM_FCBSPTR,G_RECORD + R_TABLE(a5)
	move.w LM_FSFCBLEN,G_RECORD + R_FCBLEN(a5)
9:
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

| a0 = the block of the file G_PB2 opened (FCBSPtr + its reference number), d1 = its fcbFlNm
read_block:
	movea.l LM_FCBSPTR,a0
	moveq #0,d0
	move.w G_PB2 + IO_REFNUM(a5),d0
	adda.l d0,a0
	move.l (a0),d1
	rts

clear_pb:
	lea G_PB(a5),a0
	moveq #PB_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	rts

clear_pb2:
	lea G_PB2(a5),a0
	moveq #PB_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	rts

set_name:
	lea result_name(pc),a0
	move.l a0,G_PB + IO_NAMEPTR(a5)
	rts

	.even
data_name:	.byte 11
	.ascii "fcbdata.bin"
	.even
result_name:	.byte 11
	.ascii "FCB1.result"
