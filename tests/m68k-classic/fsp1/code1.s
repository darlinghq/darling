| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the fsp1 fixture: main. Calls _FlushCodeCache with values in D2 and A2. Writes the 32-byte result record to the file "FSP1.result" in the default
| directory, then _ExitToShell.
	.include "fsp1.inc"
	.text
seg1_start:
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)
	bsr make_spec
	move.w d3,G_RECORD + R_MAKE_NEW(a5)
	clr.w -(sp)
	pea G_SPEC(a5)
	move.l #0x54455354,-(sp)	| creator TEST
	move.l #0x54455854,-(sp)	| type TEXT
	clr.w -(sp)
	moveq #4,d0			| FSpCreate
	.word _HighLevelFSDispatch
	move.w (sp)+,G_RECORD + R_CREATE(a5)
	bsr make_spec
	move.w d3,G_RECORD + R_MAKE_OLD(a5)
	clr.w -(sp)
	pea G_SPEC(a5)
	pea G_FINFO(a5)
	moveq #7,d0			| FSpGetFInfo
	.word _HighLevelFSDispatch
	tst.w (sp)+
	move.l G_FINFO(a5),G_RECORD + R_TYPE(a5)
	clr.w -(sp)
	pea G_SPEC(a5)
	clr.b -(sp)			| fsCurPerm
	pea G_REF(a5)
	moveq #2,d0			| FSpOpenDF
	.word _HighLevelFSDispatch
	move.w (sp)+,G_RECORD + R_OPEN(a5)
	lea G_PB(a5),a0
	move.w G_REF(a5),24(a0)
	.word _Close
	clr.w -(sp)
	pea G_SPEC(a5)
	moveq #6,d0			| FSpDelete
	.word _HighLevelFSDispatch
	move.w (sp)+,G_RECORD + R_DELETE(a5)
	bsr make_spec
	move.w d3,G_RECORD + R_MAKE_GONE(a5)
	bra 9f
make_spec:
	clr.w -(sp)
	clr.w -(sp)			| vRefNum 0: the default volume
	clr.l -(sp)			| dirID 0: the default directory
	pea tmp_name(pc)
	pea G_SPEC(a5)
	moveq #1,d0			| FSMakeFSSpec
	.word _HighLevelFSDispatch
	move.w (sp)+,d3
	rts
tmp_name:	.byte 9
	.ascii "FSP1.temp"
	.even
9:
	| the result file
	bsr clear_pb
	bsr set_name
	lea G_PB(a5),a0
	.word _HCreate
	tst.w d0
	beq 10f
	cmp.w #DUP_FN_ERR,d0
	bne finish
10:	bsr clear_pb
	bsr set_name
	move.b #FS_WR_PERM,G_PB + IO_PERMSSN(a5)
	lea G_PB(a5),a0
	.word _HOpen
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

set_name:
	lea result_name(pc),a0
	move.l a0,G_PB + IO_NAMEPTR(a5)
	rts

	.even

result_name:	.byte 11
	.ascii "FSP1.result"
