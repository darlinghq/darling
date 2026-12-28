| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the dcmp1 fixture: main. Calls into the compressed segment 2 and reads compressed resources, sound and damaged, and writes
| the 44-byte record to "DCMP1.result" in the default directory.
	.include "dcmp1.inc"
	.text
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)
	jsr JT_OFFSET + 8 + 2(a5)
	move.l d0,G_RECORD + R_SEG(a5)

	move.w #128,d3
	bsr get
	move.l a2,d0
	beq 2f
	move.l (a2),a0
	move.l (a0),G_RECORD + R_DATA(a5)
	clr.l -(sp)
	move.l a2,-(sp)
	.word _SizeRsrc
	move.l (sp)+,G_RECORD + R_SIZE(a5)
	clr.l -(sp)
	move.l a2,-(sp)
	.word _MaxSizeRsrc
	move.l (sp)+,G_RECORD + R_MAX(a5)
	move.l a2,-(sp)
	move.l #4,-(sp)
	pea G_RECORD + R_PART(a5)
	move.l #4,-(sp)
	moveq #1,d0
	.word _ResourceDispatch
2:	move.w #129,d3
	bsr get
	move.w d4,G_RECORD + R_ERR(a5)
	move.l a2,d0
	beq 3f
	move.l (a2),a0
	move.l (a0),G_RECORD + R_DATA9(a5)
3:	move.w #130,d3
	bsr get
	move.w d4,G_RECORD + R_MISSING(a5)
	move.l a2,d0
	beq 4f
	move.w #1,G_RECORD + R_MISSINGH(a5)
4:	move.w #131,d3
	bsr get
	move.w d4,G_RECORD + R_BAD(a5)
	move.l a2,d0
	beq 5f
	move.w #1,G_RECORD + R_BADH(a5)
5:	move.w #132,d3
	bsr get
	move.w d4,G_RECORD + R_LENGTH(a5)
	move.w #133,d3
	bsr get
	move.w d4,G_RECORD + R_SELF(a5)

	| Compressed resources unpacked while a VBL task runs on its own thread. The task changes CurMap (which the engine hands to the
	| Resource Manager at its next trap) and makes a trap, so that both threads want the Resource Manager and the engine at once:
	| neither may wait for the one while it holds the other.
	lea G_VBL(a5),a0
	move.w #1,4(a0)			| qType vType
	lea vbl_task(pc),a1
	move.l a1,6(a0)
	move.w #1,10(a0)		| vblCount: every tick
	clr.w 12(a0)
	.word _VInstall
	move.w #STRESS_FIRST,d3
6:	bsr get
	move.l a2,d0
	beq 8f
	move.l (a2),a0
	cmp.l #0x41424344,(a0)
	bne 7f
	addq.l #1,G_RECORD + R_STRESS(a5)
7:	move.l a2,-(sp)
	.word _ReleaseResource
8:	addq.w #1,d3
	cmp.w #STRESS_FIRST + STRESS_COUNT,d3
	blt 6b
	lea G_VBL(a5),a0
	.word _VRemove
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

| GetResource('TEST', d3): the handle in a2, ResError in d4
get:
	clr.l -(sp)
	move.l #0x54455354,-(sp)
	move.w d3,-(sp)
	.word _GetResource
	move.l (sp)+,a2
	clr.w -(sp)
	.word _ResError
	move.w (sp)+,d4
	rts

| The VBL task: A0 is its record. It may run with any A5, so it uses only the stack and low memory.
vbl_task:
	move.l a0,-(sp)
	move.w CURMAP.w,-(sp)
	clr.w CURMAP.w			| the System file
	clr.l -(sp)
	.word _TickCount
	addq.l #4,sp
	move.w (sp)+,CURMAP.w
	clr.l -(sp)
	.word _TickCount
	addq.l #4,sp
	move.l (sp)+,a0
	move.w #1,10(a0)
	rts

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
	.ascii "DCMP1.result"
