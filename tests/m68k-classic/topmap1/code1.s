| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the topmap1 fixture: main. Follows TopMapHndl to the resource map of the application's file and reads the same file through CurApRefNum
| with _Read, _GetEOF and _SetFPos (the way a program reads its own resources straight from the file). Writes the result record to the file
| "TOPMAP1.result" in the default directory, then _ExitToShell.
	.include "topmap1.inc"
	.text
seg1_start:
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)
	move.w LM_CUR_AP_REF_NUM,G_RECORD + R_CURAP(a5)
	| D2 across a Toolbox trap: a start-up that looks resources up in the map itself keeps the type there across _GetResource
	move.l #0x434F4445,d2
	subq.w #4,sp
	move.l d2,-(sp)
	move.w #1,-(sp)
	.word _GetResource
	addq.w #4,sp
	move.l d2,G_RECORD + R_D2(a5)
	| the map: TopMapHndl's block (the master pointer may carry flag bits in its high byte)
	move.l LM_TOP_MAP_HNDL,d0
	move.l d0,G_RECORD + R_TOPMAP(a5)
	beq 20f
	move.l d0,a1
	move.l (a1),d0
	.word _StripAddress
	move.l d0,G_MAP(a5)
	move.l d0,a1
	move.w 20(a1),G_RECORD + R_MAPREF(a5)
	lea G_RECORD + R_MAPHEAD(a5),a2
	moveq #15,d0
2:	move.b (a1)+,(a2)+
	dbra d0,2b
	move.l G_MAP(a5),a1
	lea 22(a1),a1
	lea G_RECORD + R_MAPFIELDS(a5),a2
	moveq #5,d0
3:	move.b (a1)+,(a2)+
	dbra d0,3b
	| the resource header, read through CurApRefNum
20:	bsr clear_pb
	lea G_PB(a5),a0
	move.w LM_CUR_AP_REF_NUM,IO_REFNUM(a0)
	lea G_RECORD + R_FILEHEAD(a5),a1
	move.l a1,IO_BUFFER(a0)
	move.l #16,IO_REQCOUNT(a0)
	move.w #FS_FROM_START,IO_POSMODE(a0)
	clr.l IO_POSOFFSET(a0)
	.word _Read
	move.w d0,G_RECORD + R_READ_ERR(a5)
	move.l G_PB + IO_ACTCOUNT(a5),G_RECORD + R_READ_COUNT(a5)
	bsr clear_pb
	lea G_PB(a5),a0
	move.w LM_CUR_AP_REF_NUM,IO_REFNUM(a0)
	.word _GetEOF
	move.w d0,G_RECORD + R_EOF_ERR(a5)
	move.l G_PB + IO_MISC(a5),G_RECORD + R_EOF(a5)
	| the map's attributes and list offsets in the file: _SetFPos to them (the map offset is the header's second long), then _Read at the mark
	bsr clear_pb
	lea G_PB(a5),a0
	move.w LM_CUR_AP_REF_NUM,IO_REFNUM(a0)
	move.w #FS_FROM_START,IO_POSMODE(a0)
	move.l G_RECORD + R_FILEHEAD + 4(a5),d0
	add.l #22,d0
	move.l d0,IO_POSOFFSET(a0)
	.word _SetFPos
	move.w d0,G_RECORD + R_SETFPOS_ERR(a5)
	bsr clear_pb
	lea G_PB(a5),a0
	move.w LM_CUR_AP_REF_NUM,IO_REFNUM(a0)
	lea G_RECORD + R_FILEFIELDS(a5),a1
	move.l a1,IO_BUFFER(a0)
	move.l #6,IO_REQCOUNT(a0)
	move.w #FS_AT_MARK,IO_POSMODE(a0)
	.word _Read
	move.w d0,G_RECORD + R_READ2_ERR(a5)
	| four more resource files, each opened by another call, and the chain of maps after each step
	pea second_name(pc)
	.word _CreateResFile
	pea third_name(pc)
	.word _CreateResFile
	pea fourth_name(pc)
	.word _CreateResFile
	pea fifth_name(pc)
	.word _CreateResFile
	subq.w #2,sp
	pea second_name(pc)
	.word _OpenResFile
	move.w (sp)+,G_RECORD + R_REFS(a5)
	subq.w #2,sp
	clr.w -(sp)
	clr.l -(sp)
	pea third_name(pc)
	move.b #3,-(sp)
	.word _HOpenResFile
	move.w (sp)+,G_RECORD + R_REFS + 2(a5)
	subq.w #2,sp
	pea fourth_name(pc)
	clr.w -(sp)
	move.b #3,-(sp)
	.word _OpenRFPerm
	move.w (sp)+,G_RECORD + R_REFS + 4(a5)
	subq.w #2,sp
	clr.w -(sp)
	clr.l -(sp)
	pea fifth_name(pc)
	pea G_SPEC(a5)
	moveq #1,d0
	.word _HighLevelHFSDispatch		| FSMakeFSSpec
	addq.w #2,sp
	subq.w #2,sp
	pea G_SPEC(a5)
	move.b #3,-(sp)
	moveq #13,d0
	.word _HighLevelHFSDispatch		| FSpOpenResFile
	move.w (sp)+,G_RECORD + R_REFS + 6(a5)
	lea G_RECORD + R_OPENED(a5),a2
	bsr chain
	move.w G_RECORD + R_REFS + 2(a5),-(sp)
	.word _CloseResFile
	lea G_RECORD + R_MIDDLE(a5),a2
	bsr chain
	move.w G_RECORD + R_REFS + 6(a5),-(sp)
	.word _CloseResFile
	lea G_RECORD + R_TOP(a5),a2
	bsr chain
	move.w G_RECORD + R_REFS(a5),-(sp)
	.word _UseResFile
	move.w LM_CUR_MAP,G_RECORD + R_CURMAP(a5)
	lea G_RECORD + R_USED(a5),a2
	bsr chain
	move.w G_RECORD + R_REFS(a5),-(sp)
	.word _CloseResFile
	move.w G_RECORD + R_REFS + 4(a5),-(sp)
	.word _CloseResFile
	lea G_RECORD + R_CLOSED(a5),a2
	bsr chain
	| a program that writes the chain itself, or disposes of a map: closing the files goes on working
	subq.w #2,sp
	pea second_name(pc)
	.word _OpenResFile
	move.w (sp)+,G_RECORD + R_REFS(a5)
	subq.w #2,sp
	pea third_name(pc)
	.word _OpenResFile
	move.w (sp)+,G_RECORD + R_REFS + 2(a5)
	bsr top_map
	move.l #0x00FFFFF0,16(a1)	| the next handle of the top map: garbage
	move.w G_RECORD + R_REFS(a5),-(sp)
	.word _CloseResFile
	bsr top_map
	clr.l 16(a1)			| and NIL
	move.w G_RECORD + R_REFS + 2(a5),-(sp)
	.word _CloseResFile
	subq.w #2,sp
	pea fourth_name(pc)
	.word _OpenResFile
	move.w (sp)+,G_RECORD + R_REFS + 4(a5)
	move.l LM_TOP_MAP_HNDL,a0
	.word _DisposeHandle
	move.w G_RECORD + R_REFS + 4(a5),-(sp)
	.word _CloseResFile
	move.l #1,G_RECORD + R_SURVIVED(a5)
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

| the block of the map TopMapHndl leads to, in a1
top_map:
	move.l LM_TOP_MAP_HNDL,a1
	move.l (a1),d0
	.word _StripAddress
	move.l d0,a1
	rts

| writes the reference numbers of the maps TopMapHndl leads to, at most six, to (a2)
chain:
	move.l LM_TOP_MAP_HNDL,d0
	moveq #5,d3
1:	tst.l d0
	beq 2f
	move.l d0,a1
	move.l (a1),d0
	.word _StripAddress
	move.l d0,a1
	move.w 20(a1),(a2)+
	move.l 16(a1),d0
	dbra d3,1b
2:	rts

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

result_name:	.byte 14
	.ascii "TOPMAP1.result"
	.even
second_name:	.byte 14
	.ascii "TOPMAP1.second"
	.even
third_name:	.byte 13
	.ascii "TOPMAP1.third"
	.even
fourth_name:	.byte 14
	.ascii "TOPMAP1.fourth"
	.even
fifth_name:	.byte 13
	.ascii "TOPMAP1.fifth"
