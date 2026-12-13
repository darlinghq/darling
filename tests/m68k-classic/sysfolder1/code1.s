| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the System Folder fixture sysfolder1. A program of Mac OS with the HFS reads the directory ID of the System Folder from the Finder information
| of the volume (PBHGetVInfo: ioVFndrInfo, its first long word), makes a preferences file there, writes it and reads it back, and does the same in the folder
| Preferences of that folder (a partial pathname from the System Folder). The results go to the file "SYSFOLDER1.result".
	.include "sysfolder1.inc"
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

	| the volume's Finder information
	move.w #1,G_RECORD + R_STAGE(a5)
	bsr clear_pb
	lea G_PB(a5),a0
	.word _HGetVInfo
	move.w d0,G_RECORD + R_VINFO_ERR(a5)
	move.w G_PB + IO_VREFNUM(a5),G_VREF(a5)
	move.l G_PB + IO_VFNDRINFO(a5),G_DIRID(a5)
	move.l G_DIRID(a5),G_RECORD + R_DIRID(a5)

	move.w #2,G_RECORD + R_STAGE(a5)
	lea name_1(pc),a1
	lea G_RECORD + R_FILE1(a5),a2
	bsr do_file
	move.w #3,G_RECORD + R_STAGE(a5)
	lea name_2(pc),a1
	lea G_RECORD + R_FILE2(a5),a2
	bsr do_file

	move.w #4,G_RECORD + R_STAGE(a5)
	bsr write_result
	.word _ExitToShell

| do_file: a1 = the name (a pascal string), a2 = where the five results and the eight bytes read back go. Creates the file in the directory G_DIRID of
| the volume G_VREF (an existing file is not an error), writes "SYSFOLD1" at its start and reads it back.
do_file:
	bsr set_dir
	move.l a1,G_PB + IO_NAMEPTR(a5)
	lea G_PB(a5),a0
	.word _HCreate
	cmp.w #DUP_FN_ERR,d0
	bne 1f
	moveq #0,d0
1:	move.w d0,(a2)
	bsr set_dir
	move.l a1,G_PB + IO_NAMEPTR(a5)
	move.b #FS_WR_PERM,G_PB + IO_PERMSSN(a5)
	lea G_PB(a5),a0
	.word _HOpen
	move.w d0,2(a2)
	move.w G_PB + IO_REFNUM(a5),d3
	bne.s 2f
	bra 9f
2:	bsr clear_pb
	move.w d3,G_PB + IO_REFNUM(a5)
	lea data(pc),a0
	move.l a0,G_PB + IO_BUFFER(a5)
	move.l #8,G_PB + IO_REQCOUNT(a5)
	move.w #FS_FROM_START,G_PB + IO_POSMODE(a5)
	lea G_PB(a5),a0
	.word _Write
	move.w d0,4(a2)
	bsr clear_pb
	move.w d3,G_PB + IO_REFNUM(a5)
	lea G_PB(a5),a0
	.word _Close
	bsr set_dir
	move.l a1,G_PB + IO_NAMEPTR(a5)
	move.b #FS_RD_PERM,G_PB + IO_PERMSSN(a5)
	lea G_PB(a5),a0
	.word _HOpen
	move.w d0,6(a2)
	move.w G_PB + IO_REFNUM(a5),d3
	beq 9f
	bsr clear_pb
	move.w d3,G_PB + IO_REFNUM(a5)
	lea G_BUF(a5),a0
	move.l a0,G_PB + IO_BUFFER(a5)
	move.l #8,G_PB + IO_REQCOUNT(a5)
	move.w #FS_FROM_START,G_PB + IO_POSMODE(a5)
	lea G_PB(a5),a0
	.word _Read
	move.w d0,8(a2)
	move.l G_BUF(a5),10(a2)
	move.l G_BUF + 4(a5),14(a2)
	bsr clear_pb
	move.w d3,G_PB + IO_REFNUM(a5)
	lea G_PB(a5),a0
	.word _Close
9:	rts

| a clean parameter block that names the blessed folder: the volume and the directory ID
set_dir:
	bsr clear_pb
	move.w G_VREF(a5),G_PB + IO_VREFNUM(a5)
	move.l G_DIRID(a5),G_PB + IO_DIRID(a5)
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
data:		.ascii "SYSFOLD1"
name_1:		.byte 11
	.ascii "SYSF1 Prefs"
name_2:		.byte 24
	.ascii ":Preferences:SYSF1 Prefs"
result_name:	.byte 17
	.ascii "SYSFOLDER1.result"
