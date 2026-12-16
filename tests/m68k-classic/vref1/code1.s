| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the vref1 fixture: the volume reference number -1 of the classic System names the startup volume, which Darling numbers -100. The program calls
| HGetVInfo with -1 and with -100, GetCatInfo of the root folder with -1, and HCreate and HOpen with -1 in its own folder. Writes the result record to
| "VREF1.result" and calls _ExitToShell.
	.include "vref1.inc"
	.text
seg1_start:
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)

	move.w #-1,d3				| HGetVInfo, vRefNum -1
	bsr vinfo
	move.w d0,G_RECORD + R_VI1_ERR(a5)
	move.w G_PB + IO_VREFNUM(a5),G_RECORD + R_VI1_VREF(a5)
	move.w G_PB + IO_VATRB(a5),G_RECORD + R_VI1_ATRB(a5)
	move.w #-100,d3
	bsr vinfo
	move.w d0,G_RECORD + R_VI2_ERR(a5)
	move.w G_PB + IO_VREFNUM(a5),G_RECORD + R_VI2_VREF(a5)
	move.w G_PB + IO_VATRB(a5),G_RECORD + R_VI2_ATRB(a5)

	bsr clear_pb				| GetCatInfo of the root folder (ID 2), vRefNum -1
	lea G_NAME(a5),a0
	clr.b (a0)
	move.l a0,G_PB + IO_NAMEPTR(a5)
	move.w #-1,G_PB + IO_VREFNUM(a5)
	move.w #-1,G_PB + IO_DIRINDEX(a5)
	move.l #2,G_PB + IO_DIRID(a5)
	lea G_PB(a5),a0
	moveq #9,d0
	.word _HFSDispatch
	move.w d0,G_RECORD + R_CAT_ERR(a5)
	move.l G_PB + IO_DIRID(a5),G_RECORD + R_CAT_DIR(a5)

	bsr clear_pb				| HCreate in the default folder (dirID 0), vRefNum -1
	lea file_name(pc),a0
	move.l a0,G_PB + IO_NAMEPTR(a5)
	move.w #-1,G_PB + IO_VREFNUM(a5)
	lea G_PB(a5),a0
	.word _HCreate
	cmp.w #DUP_FN_ERR,d0
	bne 2f
	moveq #0,d0
2:	move.w d0,G_RECORD + R_CREATE_ERR(a5)

	bsr clear_pb				| HOpen of it
	lea file_name(pc),a0
	move.l a0,G_PB + IO_NAMEPTR(a5)
	move.w #-1,G_PB + IO_VREFNUM(a5)
	move.b #FS_WR_PERM,G_PB + IO_PERMSSN(a5)
	lea G_PB(a5),a0
	.word _HOpen
	move.w d0,G_RECORD + R_OPEN_ERR(a5)
	tst.w d0
	bne 3f
	lea G_PB(a5),a0
	.word _Close
3:	bsr write_result
	.word _ExitToShell

| HGetVInfo of the volume d3, the answer in G_PB
vinfo:
	bsr clear_pb
	move.w d3,G_PB + IO_VREFNUM(a5)
	lea G_PB(a5),a0
	.word _HGetVInfo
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
	.ascii "VREF1.result"

title:	.byte 1
	.ascii "T"
	.even

file_name:	.byte 9
	.ascii "VREF1.tmp"
	.even
