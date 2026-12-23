| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the vpath1 fixture: a partial pathname (it starts with a colon) with the volume reference number of the startup volume and no
| directory ID starts at the root directory of the volume when the default directory does not have its first name (Inside Macintosh: Files,
| "Names and Pathnames"), and at the default directory when it does. The test runs the program from a folder of the startup volume, so the
| default directory is there. Writes the result record to "VPATH1.result" and calls _ExitToShell.
	.include "vpath1.inc"
	.text
seg1_start:
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)

	lea dir_path(pc),a1
	bsr lookup
	move.w d0,G_RECORD + R_ROOT_ERR(a5)
	move.l G_PB + IO_DIRID(a5),G_RECORD + R_ROOT_ID(a5)
	move.l G_PB + IO_DRPARID(a5),G_RECORD + R_ROOT_PAR(a5)
	lea file_path(pc),a1
	bsr lookup
	move.w d0,G_RECORD + R_FILE_ERR(a5)
	lea def_path(pc),a1
	bsr lookup
	move.w d0,G_RECORD + R_DEF_ERR(a5)
	lea none_path(pc),a1
	bsr lookup
	move.w d0,G_RECORD + R_NONE_ERR(a5)
finish:
	bsr write_result
	.word _ExitToShell

| GetCatInfo of the partial pathname a1 with the startup volume's number and directory ID 0; the error in d0
lookup:
	bsr clear_pb
	move.l a1,G_PB + IO_NAMEPTR(a5)
	move.w #BOOT_VREF,G_PB + IO_VREFNUM(a5)
	bra catinfo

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
result_name:	.byte 13
	.ascii "VPATH1.result"
dir_path:	.byte 5
	.ascii ":usr:"
file_path:	.byte 13
	.ascii ":usr:bin:true"
def_path:	.byte 7
	.ascii ":vpath1"
none_path:	.byte 15
	.ascii ":usr:vpath1none"
	.even
