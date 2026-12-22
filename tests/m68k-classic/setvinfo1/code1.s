| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the setvinfo1 fixture: PBSetVInfo (HFSDispatch, selector 11) on the startup volume and on a volume that is not there (Inside Macintosh: Files,
| "Volume Information"). Writes the result record to "SETVINFO1.result" and calls _ExitToShell.
	.include "setvinfo1.inc"
	.text
seg1_start:
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)

	bsr clear_pb				| the startup volume, with a creation date in the record
	move.l #0x12345678,G_PB + IO_VCRDATE(a5)
	lea G_PB(a5),a0
	moveq #SELECTOR_SETVINFO,d0
	.word _HFSDispatch
	move.w d0,G_RECORD + R_OK(a5)
	move.l G_PB + IO_VCRDATE(a5),G_RECORD + R_CRDATE(a5)

	bsr clear_pb				| a volume that is not there
	move.w #-5,G_PB + IO_VREFNUM(a5)
	lea G_PB(a5),a0
	moveq #SELECTOR_SETVINFO,d0
	.word _HFSDispatch
	move.w d0,G_RECORD + R_BAD(a5)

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
result_name:	.byte 16
	.ascii "SETVINFO1.result"

title:	.byte 1
	.ascii "T"
	.even

