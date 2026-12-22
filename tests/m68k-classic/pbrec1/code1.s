| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the old-record fixture pbrec1. The old File Manager calls (PBOpen, PBGetFInfo, PBGetCatInfo, PBGetVol, PBCreate, PBDelete) fill parameter
| blocks of the sizes Inside Macintosh: Files gives them; the program puts each in front of other data, as a program does that keeps the block in a stack
| frame, and checks that the call leaves everything after the record and after the Str31 name buffer alone. The directory has a file whose name is longer
| than 31 characters (a host name), which the indexed calls return. Results go to the file "PBREC1.result".
	.include "pbrec1.inc"
	.text
seg1_start:
	.word 0, 1

main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 2 - 1,d0
1:	clr.w (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)

	pea G_QD_THEPORT(a5)
	.word _InitGraf

	| the files the calls look at: a short name and a name of 40 characters
	move.w #1,G_RECORD + R_STAGE(a5)
	lea data_name(pc),a0
	bsr hcreate
	lea long_name(pc),a0
	bsr hcreate

	| PBOpen of the short-named file, closed again
	move.w #2,G_RECORD + R_STAGE(a5)
	moveq #50,d3
	bsr prep
	lea data_name(pc),a0
	move.l a0,G_PB + IO_NAMEPTR(a5)
	move.b #FS_RD_PERM,G_PB + IO_PERMSSN(a5)
	lea G_PB(a5),a0
	.word _Open
	move.w d0,G_RECORD + R_OPEN(a5)
	move.w G_PB + IO_REFNUM(a5),d6
	bsr count
	move.w d1,G_RECORD + R_OPEN + 2(a5)
	bsr clear_hpb
	move.w d6,G_HPB + IO_REFNUM(a5)
	lea G_HPB(a5),a0
	.word _Close

	| PBGetFInfo by index
	move.w #3,G_RECORD + R_STAGE(a5)
	moveq #0,d4
	moveq #0,d5
	moveq #1,d6
1:	moveq #80,d3
	bsr prep
	move.w d6,G_PB + IO_FDIRINDEX(a5)
	lea G_PB(a5),a0
	.word _GetFInfo
	bsr after_index
	tst.w d7
	bne.s 2f
	addq.w #1,d6
	cmp.w #MAX_INDEX,d6
	blt.s 1b
2:	lea G_RECORD + R_GETFINFO(a5),a2
	bsr index_result

	| PBGetCatInfo by index (HFSDispatch, selector 9)
	move.w #4,G_RECORD + R_STAGE(a5)
	moveq #0,d4
	moveq #0,d5
	moveq #1,d6
1:	moveq #108,d3
	bsr prep
	move.w d6,G_PB + IO_FDIRINDEX(a5)
	lea G_PB(a5),a0
	moveq #SEL_GETCATINFO,d0
	.word _HFSDispatch
	bsr after_index
	tst.w d7
	bne.s 2f
	addq.w #1,d6
	cmp.w #MAX_INDEX,d6
	blt.s 1b
2:	lea G_RECORD + R_GETCAT(a5),a2
	bsr index_result

	| PBGetVol
	move.w #5,G_RECORD + R_STAGE(a5)
	moveq #50,d3
	bsr prep
	lea G_PB(a5),a0
	.word _GetVol
	move.w d0,G_RECORD + R_GETVOL(a5)
	bsr count
	move.w d1,G_RECORD + R_GETVOL + 2(a5)
	moveq #0,d0
	move.b G_NAME(a5),d0
	move.w d0,G_RECORD + R_GETVOL + 4(a5)

	| PBCreate and PBDelete of a scratch file
	move.w #6,G_RECORD + R_STAGE(a5)
	moveq #50,d3
	bsr prep
	lea tmp_name(pc),a0
	move.l a0,G_PB + IO_NAMEPTR(a5)
	lea G_PB(a5),a0
	.word _Create
	cmp.w #DUP_FN_ERR,d0
	bne.s 1f
	moveq #0,d0
1:	move.w d0,G_RECORD + R_CREATE(a5)
	bsr count
	move.w d1,G_RECORD + R_CREATE + 2(a5)
	move.w #7,G_RECORD + R_STAGE(a5)
	moveq #50,d3
	bsr prep
	lea tmp_name(pc),a0
	move.l a0,G_PB + IO_NAMEPTR(a5)
	lea G_PB(a5),a0
	.word _Delete
	move.w d0,G_RECORD + R_DELETE(a5)
	bsr count
	move.w d1,G_RECORD + R_DELETE + 2(a5)

	move.w #STAGES,G_RECORD + R_STAGE(a5)
	bsr write_result
	.word _ExitToShell

| prep: d3 = the size of the old record. Clears the block and the name buffer, sets the guard bytes after the record and after the 32-byte name buffer, and
| points ioNamePtr at the buffer.
prep:
	lea G_PB(a5),a0
	move.w #256 - 1,d0
1:	clr.b (a0)+
	dbra d0,1b
	lea G_PB(a5),a0
	adda.w d3,a0
	move.w #GUARD_SIZE - 1,d0
2:	move.b #GUARD_FILL,(a0)+
	dbra d0,2b
	lea G_NAME(a5),a0
	moveq #32 - 1,d0
3:	clr.b (a0)+
	dbra d0,3b
	moveq #NAME_GUARD - 1,d0
4:	move.b #GUARD_FILL,(a0)+
	dbra d0,4b
	lea G_NAME(a5),a0
	move.l a0,G_PB + IO_NAMEPTR(a5)
	rts

| count: d3 = the size of the old record. d1 = the number of guard bytes (after the record and after the name buffer) that are not as they were.
count:
	moveq #0,d1
	lea G_PB(a5),a0
	adda.w d3,a0
	move.w #GUARD_SIZE - 1,d0
1:	cmp.b #GUARD_FILL,(a0)+
	beq.s 2f
	addq.w #1,d1
2:	dbra d0,1b
	lea G_NAME + 32(a5),a0
	moveq #NAME_GUARD - 1,d0
3:	cmp.b #GUARD_FILL,(a0)+
	beq.s 4f
	addq.w #1,d1
4:	dbra d0,3b
	rts

| after_index: after a call by index. d7 = the error; adds the changed guard bytes to d4 and keeps the longest name length byte in d5.
after_index:
	move.w d0,d7
	bsr count
	add.w d1,d4
	moveq #0,d0
	move.b G_NAME(a5),d0
	cmp.w d5,d0
	bls.s 1f
	move.w d0,d5
1:	rts

| index_result: a2 = the case's three result words; d7 = the error that ended the indexing, d4 = changed guard bytes, d5 = longest name length byte.
index_result:
	move.w d7,(a2)
	move.w d4,2(a2)
	move.w d5,4(a2)
	rts

| hcreate: a0 = the name of a file to create in the default directory (an existing file is left as it is)
hcreate:
	move.l a0,-(sp)
	bsr clear_hpb
	move.l (sp)+,G_HPB + IO_NAMEPTR(a5)
	lea G_HPB(a5),a0
	.word _HCreate
	rts

write_result:
	bsr clear_hpb
	bsr set_name
	lea G_HPB(a5),a0
	.word _HCreate
	tst.w d0
	beq 10f
	cmp.w #DUP_FN_ERR,d0
	bne 20f
10:	bsr clear_hpb
	bsr set_name
	move.b #FS_WR_PERM,G_HPB + IO_PERMSSN(a5)
	lea G_HPB(a5),a0
	.word _HOpen
	tst.w d0
	bne 20f
	lea G_RECORD(a5),a0
	move.l a0,G_HPB + IO_BUFFER(a5)
	move.l #RECORD_SIZE,G_HPB + IO_REQCOUNT(a5)
	move.w #FS_FROM_START,G_HPB + IO_POSMODE(a5)
	clr.l G_HPB + IO_POSOFFSET(a5)
	lea G_HPB(a5),a0
	.word _Write
	lea G_HPB(a5),a0
	.word _Close
20:	rts

clear_hpb:
	lea G_HPB(a5),a0
	moveq #PB_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	rts

set_name:
	lea result_name(pc),a0
	move.l a0,G_HPB + IO_NAMEPTR(a5)
	rts

	.even
result_name:	.byte 13
	.ascii "PBREC1.result"
	.even
data_name:	.byte 11
	.ascii "PBREC1.data"
	.even
long_name:	.byte 40
	.ascii "PBREC1.file-name-longer-than-31-chars-ok"
	.even
tmp_name:	.byte 10
	.ascii "PBREC1.tmp"
