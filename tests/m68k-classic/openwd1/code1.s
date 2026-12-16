| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the working directory fixture openwd1. A program of Mac OS with the HFS finds the directory ID of its default directory (GetVol, then
| PBGetWDInfo), makes a folder and a file in it, opens a working directory for the folder by its name relative to the default directory
| (PBOpenWD with ioNamePtr, ioVRefNum and ioWDDirID: the folder is the one the name names, not the directory of ioWDDirID) and finds the file in it by the
| working directory reference number. The results go to the file "OPENWD1.result".
	.include "openwd1.inc"
	.text
seg1_start:
	.word 0, 1

main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)

	pea G_QD_THEPORT(a5)
	.word _InitGraf
	.word _InitFonts
	.word _InitWindows
	.word _InitMenus
	.word _TEInit
	clr.l -(sp)
	.word _InitDialogs

	| the default directory
	move.w #1,G_RECORD + R_STAGE(a5)
	bsr clear_pb
	lea G_PB(a5),a0
	.word _GetVol
	move.w G_PB + IO_VREFNUM(a5),G_RECORD + R_VREF(a5)
	bsr clear_pb
	move.w G_RECORD + R_VREF(a5),G_PB + IO_VREFNUM(a5)
	moveq #SEL_GETWDINFO,d0
	lea G_PB(a5),a0
	.word _HFSDispatch
	move.w d0,G_RECORD + R_WDINFO_ERR(a5)
	move.w G_PB + IO_WDVREFNUM(a5),G_RECORD + R_VOL(a5)
	move.l G_PB + IO_DIRID(a5),G_RECORD + R_BASE(a5)

	| the folder and the file in it
	move.w #2,G_RECORD + R_STAGE(a5)
	bsr clear_pb
	lea sub_name(pc),a0
	move.l a0,G_PB + IO_NAMEPTR(a5)
	move.w G_RECORD + R_VOL(a5),G_PB + IO_VREFNUM(a5)
	move.l G_RECORD + R_BASE(a5),G_PB + IO_DIRID(a5)
	moveq #SEL_DIRCREATE,d0
	lea G_PB(a5),a0
	.word _HFSDispatch
	move.w d0,G_RECORD + R_DIRCREATE_ERR(a5)
	move.l G_PB + IO_DIRID(a5),G_RECORD + R_SUB(a5)
	bsr clear_pb
	lea file_name(pc),a0
	move.l a0,G_PB + IO_NAMEPTR(a5)
	move.w G_RECORD + R_VOL(a5),G_PB + IO_VREFNUM(a5)
	move.l G_RECORD + R_SUB(a5),G_PB + IO_DIRID(a5)
	lea G_PB(a5),a0
	.word _HCreate
	move.w d0,G_RECORD + R_CREATE_ERR(a5)

	| a working directory for the folder, by its name relative to the application's folder
	move.w #3,G_RECORD + R_STAGE(a5)
	lea sub_name(pc),a1
	bsr open_wd
	move.w d0,G_RECORD + R_OPENWD_ERR(a5)
	move.w G_PB + IO_VREFNUM(a5),G_RECORD + R_WD(a5)
	bsr clear_pb
	move.w G_RECORD + R_WD(a5),G_PB + IO_VREFNUM(a5)
	moveq #SEL_GETWDINFO,d0
	lea G_PB(a5),a0
	.word _HFSDispatch
	move.w d0,G_RECORD + R_INFO_ERR(a5)
	move.l G_PB + IO_DIRID(a5),G_RECORD + R_WDDIR(a5)

	| the file by a bare name in that working directory (an old-style call: the volume reference number is the working directory's)
	move.w #4,G_RECORD + R_STAGE(a5)
	bsr clear_pb
	lea file_name(pc),a0
	move.l a0,G_PB + IO_NAMEPTR(a5)
	move.w G_RECORD + R_WD(a5),G_PB + IO_VREFNUM(a5)
	lea G_PB(a5),a0
	.word _GetFInfo
	move.w d0,G_RECORD + R_FINFO_ERR(a5)

	| names that are not a folder there
	move.w #5,G_RECORD + R_STAGE(a5)
	lea nofolder_name(pc),a1
	bsr open_wd
	move.w d0,G_RECORD + R_NOFOLDER_ERR(a5)
	lea file_name(pc),a1
	bsr open_wd
	move.w d0,G_RECORD + R_FILENAME_ERR(a5)

	| a partial pathname
	move.w #6,G_RECORD + R_STAGE(a5)
	lea partial_name(pc),a1
	bsr open_wd
	move.w d0,G_RECORD + R_PARTIAL_ERR(a5)
	move.w G_PB + IO_VREFNUM(a5),G_RECORD + R_PARTIAL_WD(a5)
	bsr clear_pb
	move.w G_RECORD + R_PARTIAL_WD(a5),G_PB + IO_VREFNUM(a5)
	moveq #SEL_GETWDINFO,d0
	lea G_PB(a5),a0
	.word _HFSDispatch
	move.l G_PB + IO_DIRID(a5),G_RECORD + R_PARTIAL_DIR(a5)

	move.w #7,G_RECORD + R_STAGE(a5)
	bsr write_result
	.word _ExitToShell

| open_wd: a1 = the name; PBOpenWD on it relative to the application's folder (R_VOL, R_BASE); the result in d0, the working directory in the block
open_wd:
	bsr clear_pb
	move.l a1,G_PB + IO_NAMEPTR(a5)
	move.w G_RECORD + R_VOL(a5),G_PB + IO_VREFNUM(a5)
	move.l #0x4F574431,G_PB + IO_WDPROCID(a5)
	move.l G_RECORD + R_BASE(a5),G_PB + IO_DIRID(a5)
	moveq #SEL_OPENWD,d0
	lea G_PB(a5),a0
	.word _HFSDispatch
	rts

write_result:
	bsr clear_pb
	lea result_name(pc),a0
	move.l a0,G_PB + IO_NAMEPTR(a5)
	lea G_PB(a5),a0
	.word _HCreate
	tst.w d0
	beq 10f
	cmp.w #DUP_FN_ERR,d0
	bne 20f
10:	bsr clear_pb
	lea result_name(pc),a0
	move.l a0,G_PB + IO_NAMEPTR(a5)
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

	.even
sub_name:	.byte 7
	.ascii "OWD1SUB"
file_name:	.byte 8
	.ascii "OWD1FILE"
nofolder_name:	.byte 8
	.ascii "OWD1NOPE"
partial_name:	.byte 8
	.ascii ":OWD1SUB"
result_name:	.byte 14
	.ascii "OPENWD1.result"
