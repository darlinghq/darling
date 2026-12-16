| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the vols1 fixture: a mounted disk image (the classic HFS volume ClassicFixture, which the test attached before it starts the program)
| is a volume of the File Manager. The program lists the volumes with PBHGetVInfo by index, finds the one named ClassicFixture, asks for its root
| directory by the volume's number (GetCatInfo with dirID 2) and for the parent of the root (dirID 1), finds the volume by the full path
| "ClassicFixture:Nested:Cafe", opens that file on the volume and reads it. Writes the result record to "VOLS1.result" and calls _ExitToShell.
	.include "vols1.inc"
	.text
seg1_start:
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)

	| the volumes, by index
	moveq #1,d3
volumes:
	bsr clear_pb
	lea G_NAME(a5),a0
	move.l a0,G_PB + IO_NAMEPTR(a5)
	move.w d3,G_PB + IO_VOLINDEX(a5)
	lea G_PB(a5),a0
	.word _HGetVInfo
	tst.w d0
	bne volumes_done
	addq.w #1,G_RECORD + R_NVOLS(a5)
	lea G_NAME(a5),a0		| the name against "ClassicFixture"
	lea vol_name(pc),a1
	moveq #0,d1
	move.b (a0)+,d1
	cmp.b (a1)+,d1
	bne next_volume
	subq.w #1,d1
1:	cmpm.b (a1)+,(a0)+
	bne next_volume
	dbra d1,1b
	move.w d3,G_RECORD + R_FOUND(a5)
	move.w G_PB + IO_VREFNUM(a5),G_RECORD + R_VREF(a5)
	move.w G_PB + IO_VATRB(a5),G_RECORD + R_ATRB(a5)
	move.w G_PB + IO_VSIG(a5),G_RECORD + R_SIG(a5)
next_volume:
	addq.w #1,d3
	cmp.w #32,d3
	blt volumes
volumes_done:
	tst.w G_RECORD + R_FOUND(a5)
	beq finish

	| the root directory of the volume (dirID 2), by the volume's number
	bsr clear_pb
	lea G_NAME(a5),a0
	move.l a0,G_PB + IO_NAMEPTR(a5)
	move.w G_RECORD + R_VREF(a5),G_PB + IO_VREFNUM(a5)
	move.w #-1,G_PB + IO_DIRINDEX(a5)
	move.l #2,G_PB + IO_DIRID(a5)
	bsr catinfo
	move.w d0,G_RECORD + R_ROOT_ERR(a5)
	move.l G_PB + IO_DIRID(a5),G_RECORD + R_ROOT_ID(a5)
	move.l G_PB + IO_DRPARID(a5),G_RECORD + R_ROOT_PAR(a5)
	lea G_NAME(a5),a0
	lea G_RECORD + R_ROOT_NAME(a5),a1
	moveq #19,d0
	cmp.b (a0),d0
	bhs 2f
	move.b d0,(a0)
2:	moveq #0,d0
	move.b (a0),d0
3:	move.b (a0)+,(a1)+
	dbra d0,3b

	| the parent of the root (dirID 1), by the volume's number: not found
	bsr clear_pb
	lea G_NAME(a5),a0
	move.l a0,G_PB + IO_NAMEPTR(a5)
	move.w G_RECORD + R_VREF(a5),G_PB + IO_VREFNUM(a5)
	move.w #-1,G_PB + IO_DIRINDEX(a5)
	move.l #1,G_PB + IO_DIRID(a5)
	bsr catinfo
	move.w d0,G_RECORD + R_PAR_ERR(a5)

	| the file by a full path, with no volume number
	bsr clear_pb
	lea full_path(pc),a0
	move.l a0,G_PB + IO_NAMEPTR(a5)
	bsr catinfo
	move.w d0,G_RECORD + R_NAME_ERR(a5)
	move.w G_PB + IO_VREFNUM(a5),G_RECORD + R_NAME_VREF(a5)

	| the file on the volume (vRefNum, dirID 2, ":Nested:Cafe"), read
	bsr clear_pb
	lea partial_path(pc),a0
	move.l a0,G_PB + IO_NAMEPTR(a5)
	move.w G_RECORD + R_VREF(a5),G_PB + IO_VREFNUM(a5)
	move.l #2,G_PB + IO_DIRID(a5)
	move.b #FS_RD_PERM,G_PB + IO_PERMSSN(a5)
	lea G_PB(a5),a0
	.word _HOpen
	move.w d0,G_RECORD + R_OPEN_ERR(a5)
	tst.w d0
	bne finish
	move.w G_PB + IO_REFNUM(a5),d4
	bsr clear_pb
	move.w d4,G_PB + IO_REFNUM(a5)
	lea G_RECORD + R_DATA(a5),a0
	move.l a0,G_PB + IO_BUFFER(a5)
	move.l #16,G_PB + IO_REQCOUNT(a5)
	move.w #FS_FROM_START,G_PB + IO_POSMODE(a5)
	lea G_PB(a5),a0
	.word _Read
	move.w d0,G_RECORD + R_READ_ERR(a5)
	move.l G_PB + IO_ACTCOUNT(a5),G_RECORD + R_READ_N(a5)
	bsr clear_pb
	move.w d4,G_PB + IO_REFNUM(a5)
	lea G_PB(a5),a0
	.word _Close
finish:
	bsr write_result
	.word _ExitToShell

| GetCatInfo of the parameter block G_PB; the error in d0
catinfo:
	lea G_PB(a5),a0
	moveq #9,d0
	.word _HFSDispatch
	rts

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
	.ascii "VOLS1.result"
vol_name:	.byte 14
	.ascii "ClassicFixture"
full_path:	.byte 26
	.ascii "ClassicFixture:Nested:Cafe"
partial_path:	.byte 12
	.ascii ":Nested:Cafe"
	.even
