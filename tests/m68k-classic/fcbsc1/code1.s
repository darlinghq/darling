| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the fcbsc1 fixture: PBGetFCBInfo (the HFS dispatch selector 8) on CurApRefNum, the reference number of the application's own resource file, gives the
| file's name (Inside Macintosh: Files, "PBGetFCBInfo"): noErr and the name of the file. Writes the result record to "FCBSC1.result" and calls _ExitToShell.
	.include "fcbsc1.inc"
	.text
seg1_start:
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)

	lea G_FCBPB(a5),a0
	moveq #PB_SIZE / 4 - 1,d0
2:	clr.l (a0)+
	dbra d0,2b
	lea G_FCBPB(a5),a0
	lea G_NAME(a5),a1
	move.l a1,IO_NAMEPTR(a0)
	move.w CurApRefNum,IO_REFNUM(a0)
	clr.w IO_FCBINDX(a0)
	moveq #8,d0				| PBGetFCBInfo
	.word _HFSDispatch
	move.w d0,G_RECORD + R_ERR(a5)
	lea G_NAME(a5),a0
	lea G_RECORD + R_NAME(a5),a1
	move.l (a0)+,(a1)+
	move.l (a0),(a1)
	bsr open_own_file
	bsr write_result
	.word _ExitToShell

| Opens the file that the FCB describes the way a program that wants its own data fork does: by the volume, the folder and the name
| that PBGetFCBInfo gave (PBHOpen, ioDirID = ioFCBParID), then closes it again.
open_own_file:
	bsr clear_pb
	lea G_FCBPB(a5),a1
	lea G_NAME(a5),a2
	move.l a2,G_PB + IO_NAMEPTR(a5)
	move.w FCB_VREFNUM(a1),G_PB + IO_VREFNUM(a5)
	move.l FCB_PARID(a1),G_PB + IO_DIRID(a5)
	move.b #FS_RD_PERM,G_PB + IO_PERMSSN(a5)
	lea G_PB(a5),a0
	.word _HOpen
	move.w d0,G_RECORD + R_OPENERR(a5)
	tst.w d0
	bne 1f
	lea G_PB(a5),a0
	.word _Close
1:	rts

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
result_name:	.byte 13
	.ascii "FCBSC1.result"
