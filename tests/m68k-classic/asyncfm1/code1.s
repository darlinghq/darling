| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the asyncfm1 fixture: main. Makes asynchronous File Manager calls (with and without a completion routine) and the synchronous calls that the
| classic layer serves besides, and records, for each call, D0 and ioResult, and for some the value that the call answered. Writes the result record to the
| file "ASYNCFM1.result" in the default directory, then _ExitToShell. The list of values is the one of check_result.py.
	.include "asyncfm1.inc"

| rec_call stores D0 and ioResult of G_PB; rec_word stores D0.w alone
	.macro REC
	bsr rec_call
	.endm
	.macro RECW
	bsr rec_word
	.endm
| record a flag: 1 when the value is not zero / equal
	.macro FLAGW src
	move.w \src,d0
	sne d0
	and.w #1,d0
	bsr rec_word
	.endm
	.macro FLAGL src
	move.l \src,d0
	sne d0
	and.w #1,d0
	bsr rec_word
	.endm
	.macro NAME label
	lea \label(pc),a0
	move.l a0,G_PB + IO_NAMEPTR(a5)
	.endm
	.macro COMP
	lea completion(pc),a0
	move.l a0,G_PB + IO_COMPLETION(a5)
	.endm
	.macro CALL trap
	lea G_PB(a5),a0
	move.l a0,G_RECORD + R_PBADDR(a5)
	.word \trap
	.endm
	.macro DCALL trap, sel
	moveq #\sel,d0
	lea G_PB(a5),a0
	move.l a0,G_RECORD + R_PBADDR(a5)
	.word \trap
	.endm

	.text
seg1_start:
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD(a5)
	clr.w G_IDX(a5)

	| the files
	bsr clear_pb
	NAME nA
	CALL _Create
	bsr clear_pb
	NAME nE
	CALL _Create
	bsr clear_pb
	NAME nF
	CALL _Create
	| E gets 3 bytes, F 9 bytes
	lea nE(pc),a1
	moveq #3,d2
	bsr set_length
	lea nF(pc),a1
	moveq #9,d2
	bsr set_length

	| 0-1 PBHRenameAsync AFM1A -> AFM1B, with a completion routine
	bsr clear_pb
	NAME nA
	lea nB(pc),a0
	move.l a0,G_PB + IO_MISC(a5)
	COMP
	CALL _HRenameAsync
	REC
	| 2-5 the old name is gone, the new one is there
	bsr clear_pb
	NAME nA
	CALL _GetFInfo
	REC
	bsr clear_pb
	NAME nB
	CALL _GetFInfo
	REC
	| 6-7 PBSetFLockAsync; 8-9 the file cannot be deleted; 10-11 PBRstFLockAsync with a completion routine
	bsr clear_pb
	NAME nB
	CALL _SetFLockAsync
	REC
	bsr clear_pb
	NAME nB
	CALL _Delete
	REC
	bsr clear_pb
	NAME nB
	COMP
	CALL _RstFLockAsync
	REC
	| 12-14 PBGetVolAsync with a completion routine, and the reference number it answers
	bsr clear_pb
	COMP
	CALL _GetVolAsync
	REC
	move.w G_PB + IO_VREFNUM(a5),G_VREF(a5)
	FLAGW G_VREF(a5)
	| 15-16 PBSetVolAsync with that reference number
	bsr clear_pb
	move.w G_VREF(a5),G_PB + IO_VREFNUM(a5)
	CALL _SetVolAsync
	REC
	| 17-18 PBHGetVInfoAsync of the default volume; 19 its drive number
	bsr clear_pb
	move.w G_VREF(a5),G_PB + IO_VREFNUM(a5)
	CALL _HGetVInfoAsync
	REC
	move.w G_PB + IO_VDRVINFO(a5),d0
	RECW
	| 20-22 PBDirCreateAsync: the folder AFM1D, its ID is not zero
	bsr clear_pb
	NAME nD
	move.w G_VREF(a5),G_PB + IO_VREFNUM(a5)
	DCALL _HFSDispatchAsync, SEL_DIRCREATE
	REC
	move.l G_PB + IO_DIRID(a5),G_DIR(a5)
	FLAGL G_DIR(a5)
	| 23-25 PBOpenWDAsync with a completion routine; the reference number it answers is not zero
	bsr clear_pb
	NAME nD
	move.w G_VREF(a5),G_PB + IO_VREFNUM(a5)
	move.l #0x41464D31,G_PB + IO_WDPROCID(a5)
	COMP
	DCALL _HFSDispatchAsync, SEL_OPENWD
	REC
	move.w G_PB + IO_VREFNUM(a5),G_WD(a5)
	FLAGW G_WD(a5)
	| 26-28 PBGetWDInfoAsync: the directory of the working directory is the folder
	bsr clear_pb
	move.w G_WD(a5),G_PB + IO_VREFNUM(a5)
	DCALL _HFSDispatchAsync, SEL_GETWDINFO
	REC
	move.l G_PB + IO_DIRID(a5),d0
	cmp.l G_DIR(a5),d0
	seq d0
	and.w #1,d0
	RECW
	| 29-30 PBCatMoveAsync: AFM1B into the folder; 31-34 it is there by the working directory and not in the default directory
	bsr clear_pb
	NAME nB
	move.w G_VREF(a5),G_PB + IO_VREFNUM(a5)
	move.l G_DIR(a5),G_PB + IO_NEWDIRID(a5)
	DCALL _HFSDispatchAsync, SEL_CATMOVE
	REC
	bsr clear_pb
	NAME nB
	move.w G_WD(a5),G_PB + IO_VREFNUM(a5)
	CALL _GetFInfo
	REC
	bsr clear_pb
	NAME nB
	CALL _GetFInfo
	REC
	| 35-37 an open path to it, 38-40 PBGetFCBInfoAsync: the parent directory is the folder
	bsr clear_pb
	NAME nB
	move.w G_WD(a5),G_PB + IO_VREFNUM(a5)
	move.b #FS_WR_PERM,G_PB + IO_PERMSSN(a5)
	CALL _Open
	REC
	move.w G_PB + IO_REFNUM(a5),G_REF(a5)
	FLAGW G_REF(a5)
	bsr clear_pb
	move.w G_REF(a5),G_PB + IO_REFNUM(a5)
	DCALL _HFSDispatchAsync, SEL_GETFCBINFO
	REC
	move.l G_PB + IO_FCBPARID(a5),d0
	cmp.l G_DIR(a5),d0
	seq d0
	and.w #1,d0
	RECW
	| 41-42 PBLockRangeAsync of 4 bytes; 43-44 PBUnlockRange (synchronous)
	bsr clear_pb
	move.w G_REF(a5),G_PB + IO_REFNUM(a5)
	move.l #4,G_PB + IO_REQCOUNT(a5)
	move.w #FS_FROM_START,G_PB + IO_POSMODE(a5)
	DCALL _HFSDispatchAsync, SEL_LOCKRANGE
	REC
	bsr clear_pb
	move.w G_REF(a5),G_PB + IO_REFNUM(a5)
	move.l #4,G_PB + IO_REQCOUNT(a5)
	move.w #FS_FROM_START,G_PB + IO_POSMODE(a5)
	DCALL _HFSDispatch, SEL_UNLOCKRANGE
	REC
	| 45-46 PBLockRangeAsync on a reference number that is not open, with a completion routine: rfNumErr
	bsr clear_pb
	move.w #0x7ABC,G_PB + IO_REFNUM(a5)
	move.l #4,G_PB + IO_REQCOUNT(a5)
	move.w #FS_FROM_START,G_PB + IO_POSMODE(a5)
	COMP
	DCALL _HFSDispatchAsync, SEL_LOCKRANGE
	REC
	| 47-49 PBHGetVolParmsAsync: the count of bytes answered is not zero
	bsr clear_pb
	move.w G_VREF(a5),G_PB + IO_VREFNUM(a5)
	lea G_BUF(a5),a0
	move.l a0,G_PB + IO_BUFFER(a5)
	move.l #64,G_PB + IO_REQCOUNT(a5)
	DCALL _HFSDispatchAsync, SEL_GETVOLPARMS
	REC
	FLAGL G_PB+IO_ACTCOUNT(a5)
	| 50-51 PBClose
	bsr clear_pb
	move.w G_REF(a5),G_PB + IO_REFNUM(a5)
	CALL _Close
	REC
	| 52-55 PBOpenDFAsync (the A060 dispatch, async bit) of AFM1B by the working directory; its reference number; closed again
	bsr clear_pb
	NAME nB
	move.w G_WD(a5),G_PB + IO_VREFNUM(a5)
	move.b #FS_RD_PERM,G_PB + IO_PERMSSN(a5)
	DCALL _FSDispatchAsync, SEL_OPENDF
	REC
	move.w G_PB + IO_REFNUM(a5),G_REF(a5)
	FLAGW G_REF(a5)
	bsr clear_pb
	move.w G_REF(a5),G_PB + IO_REFNUM(a5)
	CALL _Close
	REC
	| the rest is synchronous. 58-60 PBHOpenDeny of AFM1B by the working directory; 61-62 closed
	bsr clear_pb
	NAME nB
	move.w G_WD(a5),G_PB + IO_VREFNUM(a5)
	move.w #1,G_PB + IO_DENYMODES(a5)
	DCALL _HFSDispatch, SEL_OPENDENY
	REC
	FLAGW G_PB+IO_REFNUM(a5)
	move.w G_PB + IO_REFNUM(a5),G_REF(a5)
	bsr clear_pb
	move.w G_REF(a5),G_PB + IO_REFNUM(a5)
	CALL _Close
	REC
	| PBExchangeFiles of E and F: E has 9 bytes, F has 3 afterwards
	bsr clear_pb
	NAME nE
	lea nF(pc),a0
	move.l a0,G_PB + IO_DESTNAMEPTR(a5)
	DCALL _HFSDispatch, SEL_EXCHANGEFILES
	REC
	bsr file_length_e
	bsr file_length_f
	| PBHGetDirAccess of the folder by its working directory
	bsr clear_pb
	move.w G_WD(a5),G_PB + IO_VREFNUM(a5)
	DCALL _HFSDispatch, SEL_GETDIRACCESS
	REC
	| PBHMapID 0 -> a name (not empty); PBHMapName of that name -> 0
	bsr clear_pb
	lea G_NAMEBUF(a5),a0
	clr.b (a0)
	move.l a0,G_PB + IO_OBJNAMEPTR(a5)
	clr.l G_PB + IO_OBJID(a5)
	DCALL _HFSDispatch, SEL_MAPID
	REC
	move.b G_NAMEBUF(a5),d0
	and.w #0xFF,d0
	sne d0
	and.w #1,d0
	RECW
	move.l #-1,G_PB + IO_OBJID(a5)
	move.w #0,G_PB + IO_OBJTYPE(a5)
	DCALL _HFSDispatch, SEL_MAPNAME
	REC
	move.l G_PB + IO_OBJID(a5),d0
	seq d0
	and.w #1,d0
	RECW
	| the volume calls: PBOffLine of the startup volume (fBsyErr), of a volume that is not there (nsvErr); PBMountVol of the startup volume's drive number
	| (volOnLinErr when the volume reports a drive number, else nsDrvErr), of drive 99 and of drive 0 (nsDrvErr)
	bsr clear_pb
	move.w G_VREF(a5),G_PB + IO_VREFNUM(a5)
	CALL _OffLine
	REC
	bsr clear_pb
	move.w #-2000,G_PB + IO_VREFNUM(a5)
	CALL _OffLine
	REC
	bsr clear_pb
	move.w G_RECORD + R_VALS + 38(a5),G_PB + IO_VREFNUM(a5)
	CALL _MountVol
	REC
	bsr clear_pb
	move.w #99,G_PB + IO_VREFNUM(a5)
	CALL _MountVol
	REC
	bsr clear_pb
	CALL _MountVol
	REC
	| the FSSpec calls: FSpSetFLock of E, a delete of E fails, FSpRstFLock, FSpExchangeFiles (E has 3 bytes again), FSpCatMove of F into the folder
	bsr make_spec_e
	move.w d3,d0
	RECW
	clr.w -(sp)
	pea G_SPEC1(a5)
	moveq #SEL_FSPSETFLOCK,d0
	.word _HighLevelFSDispatch
	move.w (sp)+,d0
	RECW
	bsr clear_pb
	NAME nE
	CALL _Delete
	REC
	clr.w -(sp)
	pea G_SPEC1(a5)
	moveq #SEL_FSPRSTFLOCK,d0
	.word _HighLevelFSDispatch
	move.w (sp)+,d0
	RECW
	bsr make_spec_f
	clr.w -(sp)
	pea G_SPEC1(a5)
	pea G_SPEC2(a5)
	moveq #SEL_FSPEXCHANGE,d0
	.word _HighLevelFSDispatch
	move.w (sp)+,d0
	RECW
	bsr file_length_e
	bsr file_length_f
	bsr make_spec_d
	bsr make_spec_f
	clr.w -(sp)
	pea G_SPEC2(a5)
	pea G_SPEC1(a5)
	moveq #SEL_FSPCATMOVE,d0
	.word _HighLevelFSDispatch
	move.w (sp)+,d0
	RECW
	bsr clear_pb
	NAME nF
	move.w G_WD(a5),G_PB + IO_VREFNUM(a5)
	CALL _GetFInfo
	REC
	bsr clear_pb
	NAME nF
	CALL _GetFInfo
	REC

	| the result file
	bsr clear_pb
	NAME result_name
	CALL _HCreate
	tst.w d0
	beq 10f
	cmp.w #DUP_FN_ERR,d0
	bne finish
10:	bsr clear_pb
	NAME result_name
	move.b #FS_WR_PERM,G_PB + IO_PERMSSN(a5)
	CALL _HOpen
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

clear_pb:
	lea G_PB(a5),a0
	moveq #PB_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	rts

rec_call:
	move.w G_IDX(a5),d1
	lea G_RECORD + R_VALS(a5),a1
	move.w d0,0(a1,d1.w)
	move.w G_PB + IO_RESULT(a5),2(a1,d1.w)
	addq.w #4,d1
	move.w d1,G_IDX(a5)
	rts

rec_word:
	move.w G_IDX(a5),d1
	lea G_RECORD + R_VALS(a5),a1
	move.w d0,0(a1,d1.w)
	addq.w #2,d1
	move.w d1,G_IDX(a5)
	rts

| set_length: a1 the name, d2 the length: opens the file for writing, sets the end of file, closes
set_length:
	bsr clear_pb
	move.l a1,G_PB + IO_NAMEPTR(a5)
	move.b #FS_WR_PERM,G_PB + IO_PERMSSN(a5)
	CALL _Open
	tst.w d0
	bne 9f
	move.w G_PB + IO_REFNUM(a5),G_REF(a5)
	bsr clear_pb
	move.w G_REF(a5),G_PB + IO_REFNUM(a5)
	move.l d2,G_PB + IO_MISC(a5)
	lea G_PB(a5),a0
	.word _SetEOF
	bsr clear_pb
	move.w G_REF(a5),G_PB + IO_REFNUM(a5)
	lea G_PB(a5),a0
	.word _Close
9:	rts

| the length of E and F (the low word), recorded
file_length_e:
	bsr clear_pb
	NAME nE
	CALL _GetFInfo
	move.l G_PB + IO_FLLGLEN(a5),d0
	RECW
	rts
file_length_f:
	bsr clear_pb
	NAME nF
	CALL _GetFInfo
	move.l G_PB + IO_FLLGLEN(a5),d0
	RECW
	rts

| FSMakeFSSpec(0, 0, name, G_SPEC1 or G_SPEC2); d3 the result
make_spec_e:
	lea nE(pc),a1
	lea G_SPEC1(a5),a2
	bra make_spec
make_spec_f:
	lea nF(pc),a1
	lea G_SPEC2(a5),a2
	bra make_spec
make_spec_d:
	lea nD(pc),a1
	lea G_SPEC1(a5),a2
make_spec:
	clr.w -(sp)
	clr.w -(sp)
	clr.l -(sp)
	move.l a1,-(sp)
	move.l a2,-(sp)
	moveq #SEL_FSMAKESPEC,d0
	.word _HighLevelFSDispatch
	move.w (sp)+,d3
	rts

	.even
completion:
	move.l CurrentA5,a1
	addq.w #1,G_RECORD + R_CALLS(a1)
	move.w d0,G_RECORD + R_LASTD0(a1)
	cmp.l G_RECORD + R_PBADDR(a1),a0
	beq 1f
	addq.w #1,G_RECORD + R_BADA0(a1)
1:	cmp.w 16(a0),d0
	beq 2f
	addq.w #1,G_RECORD + R_BADRES(a1)
2:	rts
nA:	.byte 5
	.ascii "AFM1A"
nB:	.byte 5
	.ascii "AFM1B"
nD:	.byte 5
	.ascii "AFM1D"
nE:	.byte 5
	.ascii "AFM1E"
nF:	.byte 5
	.ascii "AFM1F"
result_name:	.byte 15
	.ascii "ASYNCFM1.result"
