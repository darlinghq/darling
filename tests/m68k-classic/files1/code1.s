| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the old-style File Manager fixture: the file cycle of the old-style calls (Create, Open, Write, SetEOF, GetEOF, SetFPos, Read,
| GetFPos, Close, SetFInfo, GetFInfo, Rename, Delete) by name in the default directory and through the reference number of a working
| directory (DirCreate, OpenWD), then GetWDInfo, GetVInfo, FlushVol, GetVol, SetVol, Eject and CloseWD. The result record goes to the file
| "FIL1.result", written with the HFS calls.
	.include "files1.inc"

	.macro PB trap
	lea G_PB(a5),a0
	.word \trap
	ext.l d0
	.endm

	.text
seg1_start:
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)
	lea G_RECORD + R_EXTRA(a5),a4

	| GetVol: the default volume, as a reference number
	bsr clear_pb
	PB _GetVol
	move.l d0,X_GETVOL(a4)
	move.w G_PB + IO_VREFNUM(a5),d1
	ext.l d1
	move.l d1,X_VREF(a4)
	move.w d1,G_SAVEVREF(a5)

	| the file cycle in the default directory
	moveq #0,d6
	lea name_a1(pc),a2
	lea name_b1(pc),a3
	move.l #R_SCOPE0,d5
	moveq #1,d4
	bsr scope

	| a directory, and a working directory for it (the user "FIL1")
	bsr clear_pb
	lea dir_name(pc),a0
	move.l a0,G_PB + IO_NAMEPTR(a5)
	move.w #SEL_DIRCREATE,d0
	lea G_PB(a5),a0
	.word _HFSDispatch
	ext.l d0
	move.l d0,X_DIRCREATE(a4)
	move.l G_PB + IO_DIRID(a5),d1
	move.l d1,X_DIRID(a4)
	bsr clear_pb
	move.l d1,G_PB + IO_DIRID(a5)
	move.l #0x46494C31,G_PB + IO_WDPROCID(a5)
	move.w #SEL_OPENWD,d0
	lea G_PB(a5),a0
	.word _HFSDispatch
	ext.l d0
	move.l d0,X_OPENWD(a4)
	move.w G_PB + IO_VREFNUM(a5),d6
	move.w d6,d1
	ext.l d1
	move.l d1,X_WDREF(a4)

	| GetWDInfo of the working directory
	bsr clear_pb
	move.w d6,G_PB + IO_VREFNUM(a5)
	move.w #SEL_GETWDINFO,d0
	lea G_PB(a5),a0
	.word _HFSDispatch
	ext.l d0
	move.l d0,X_GETWDINFO(a4)
	move.l G_PB + IO_DIRID(a5),X_INFODIR(a4)
	move.w G_PB + IO_WDVREFNUM(a5),d1
	ext.l d1
	move.l d1,X_INFOVOL(a4)
	move.l G_PB + IO_WDPROCID(a5),X_INFOPROC(a4)

	| the volume of a working directory: GetVInfo and FlushVol
	bsr clear_pb
	move.w d6,G_PB + IO_VREFNUM(a5)
	PB _GetVInfo
	move.l d0,X_GETVINFO(a4)
	bsr clear_pb
	move.w d6,G_PB + IO_VREFNUM(a5)
	PB _FlushVol
	move.l d0,X_FLUSHVOL(a4)

	| the file cycle through the working directory; the renamed file stays
	lea name_a2(pc),a2
	lea name_b2(pc),a3
	move.l #R_SCOPE1,d5
	moveq #0,d4
	bsr scope

	| SetVol to the working directory: a name in the default directory is then in that directory
	bsr clear_pb
	move.w d6,G_PB + IO_VREFNUM(a5)
	PB _SetVol
	move.l d0,X_SETVOL(a4)
	bsr clear_pb
	lea name_c(pc),a0
	move.l a0,G_PB + IO_NAMEPTR(a5)
	PB _Create
	move.l d0,X_CREATE_DEFAULT(a4)
	bsr clear_pb
	PB _GetVol
	move.w G_PB + IO_VREFNUM(a5),d1
	ext.l d1
	move.l d1,X_VREF_AFTER(a4)
	bsr clear_pb
	move.w G_SAVEVREF(a5),G_PB + IO_VREFNUM(a5)
	PB _SetVol
	move.l d0,X_SETVOL_BACK(a4)

	| Eject: the startup volume cannot be ejected
	bsr clear_pb
	move.w d6,G_PB + IO_VREFNUM(a5)
	PB _Eject
	move.l d0,X_EJECT(a4)

	| CloseWD, and a name through the closed working directory
	bsr clear_pb
	move.w d6,G_PB + IO_VREFNUM(a5)
	move.w #SEL_CLOSEWD,d0
	lea G_PB(a5),a0
	.word _HFSDispatch
	ext.l d0
	move.l d0,X_CLOSEWD(a4)
	bsr clear_pb
	lea name_c(pc),a0
	move.l a0,G_PB + IO_NAMEPTR(a5)
	move.w d6,G_PB + IO_VREFNUM(a5)
	PB _Create
	move.l d0,X_CREATE_CLOSED(a4)

	bsr write_result
	.word _ExitToShell

| The file cycle: d6.w the volume reference number, a2 the name, a3 the new name, d5.l the offset of the result block in the record,
| d4 nonzero to delete the renamed file at the end.
scope:
	move.l a4,-(sp)
	lea G_RECORD(a5),a4
	add.l d5,a4
	bsr set_name1
	PB _Create
	move.l d0,S_CREATE(a4)
	bsr set_name1
	PB _Create
	move.l d0,S_DUP(a4)
	bsr set_name1
	move.b #FS_RDWR_PERM,G_PB + IO_PERMSSN(a5)
	PB _Open
	move.l d0,S_OPEN(a4)
	move.w G_PB + IO_REFNUM(a5),d3
	| Write "HELLO" at the start
	bsr clear_pb
	move.w d3,G_PB + IO_REFNUM(a5)
	lea hello(pc),a0
	move.l a0,G_PB + IO_BUFFER(a5)
	move.l #5,G_PB + IO_REQCOUNT(a5)
	move.w #FS_FROM_START,G_PB + IO_POSMODE(a5)
	PB _Write
	move.l d0,S_WRITE(a4)
	move.l G_PB + IO_ACTCOUNT(a5),S_WRCOUNT(a4)
	| SetEOF 3, GetEOF
	bsr clear_pb
	move.w d3,G_PB + IO_REFNUM(a5)
	move.l #3,G_PB + IO_MISC(a5)
	PB _SetEOF
	move.l d0,S_SETEOF(a4)
	bsr clear_pb
	move.w d3,G_PB + IO_REFNUM(a5)
	PB _GetEOF
	move.l d0,S_GETEOF(a4)
	move.l G_PB + IO_MISC(a5),S_EOF(a4)
	| SetFPos 1 from the start, Read 2 bytes, GetFPos
	bsr clear_pb
	move.w d3,G_PB + IO_REFNUM(a5)
	move.w #FS_FROM_START,G_PB + IO_POSMODE(a5)
	move.l #1,G_PB + IO_POSOFFSET(a5)
	PB _SetFPos
	move.l d0,S_SETFPOS(a4)
	bsr clear_pb
	move.w d3,G_PB + IO_REFNUM(a5)
	lea G_BUF(a5),a0
	clr.l (a0)
	move.l a0,G_PB + IO_BUFFER(a5)
	move.l #2,G_PB + IO_REQCOUNT(a5)
	PB _Read
	move.l d0,S_READ(a4)
	move.l G_PB + IO_ACTCOUNT(a5),S_RDCOUNT(a4)
	moveq #0,d1
	move.w G_BUF(a5),d1
	move.l d1,S_RDDATA(a4)
	bsr clear_pb
	move.w d3,G_PB + IO_REFNUM(a5)
	PB _GetFPos
	move.l d0,S_GETFPOS(a4)
	move.l G_PB + IO_POSOFFSET(a5),S_POS(a4)
	bsr clear_pb
	move.w d3,G_PB + IO_REFNUM(a5)
	PB _Close
	move.l d0,S_CLOSE(a4)
	| SetFInfo: the type and creator
	bsr set_name1
	PB _GetFInfo
	move.l #0x54455854,G_PB + FI_TYPE(a5)		| 'TEXT'
	move.l #0x46495831,G_PB + FI_CREATOR(a5)	| 'FIX1'
	PB _SetFInfo
	move.l d0,S_SETFINFO(a4)
	bsr set_name1
	PB _GetFInfo
	move.l d0,S_GETFINFO(a4)
	move.l G_PB + FI_TYPE(a5),S_TYPE(a4)
	move.l G_PB + FI_CREATOR(a5),S_CREATOR(a4)
	move.l G_PB + FI_LGLEN(a5),S_LGLEN(a4)
	move.l G_PB + IO_DIRID(a5),S_FLNUM(a4)
	| Rename, then the old and the new name
	bsr set_name1
	move.l a3,G_PB + IO_MISC(a5)
	PB _Rename
	move.l d0,S_RENAME(a4)
	bsr set_name1
	PB _GetFInfo
	move.l d0,S_OLDNAME(a4)
	bsr set_name2
	PB _GetFInfo
	move.l d0,S_NEWNAME(a4)
	move.l #0x7FFF,S_DELETE(a4)
	tst.l d4
	beq 1f
	bsr set_name2
	PB _Delete
	move.l d0,S_DELETE(a4)
1:	move.l (sp)+,a4
	rts

| the block with the name a2 and the volume d6, and with a3
set_name1:
	bsr clear_pb
	move.l a2,G_PB + IO_NAMEPTR(a5)
	move.w d6,G_PB + IO_VREFNUM(a5)
	rts
set_name2:
	bsr clear_pb
	move.l a3,G_PB + IO_NAMEPTR(a5)
	move.w d6,G_PB + IO_VREFNUM(a5)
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
hello:		.ascii "HELLO"
	.even
name_a1:	.byte 3
	.ascii "f1a"
	.even
name_b1:	.byte 3
	.ascii "f1b"
	.even
name_a2:	.byte 3
	.ascii "w1a"
	.even
name_b2:	.byte 8
	.ascii "keep.txt"
	.even
name_c:		.byte 10
	.ascii "setvol.txt"
	.even
dir_name:	.byte 10
	.ascii "files1.dir"
	.even
result_name:	.byte 11
	.ascii "FIL1.result"
