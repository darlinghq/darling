| Copyright (C) 2026 Lubos Dolezel
| 68k consumer of UTF-8 written by a different process. Reuses scrap1's A5 world and trap definitions.
	.include "scrap1.inc"
	.set _SystemTask, 0xA9B4
	.set LM_SCRAP_SIZE, 0x960
	.set LM_SCRAP_COUNT, 0x968
	.set SIZE, 32
	.text
	.word 0,1
main:
	lea G_RECORD(a5),a0
	moveq #SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #0x53435032,G_RECORD(a5)	| 'SCP2'

	.word _SystemTask
	move.l LM_SCRAP_SIZE,G_RECORD+4(a5)
	move.w LM_SCRAP_COUNT,G_RECORD+8(a5)
	clr.l -(sp)
	.word _InfoScrap
	move.l (sp)+,a0
	move.w 8(a0),G_RECORD+10(a5)

	move.l #-1,G_OFF(a5)
	clr.l -(sp)
	clr.l -(sp)
	move.l #0x54455854,-(sp)	| 'TEXT'
	pea G_OFF(a5)
	.word _GetScrap
	move.l (sp)+,G_RECORD+12(a5)
	move.l G_OFF(a5),G_RECORD+28(a5)
	move.l #-1,G_OFF(a5)

	moveq #0,d0
	.word _NewHandle
	move.l a0,G_HAND(a5)
	beq 3f
	clr.l -(sp)
	move.l a0,-(sp)
	move.l #0x54455854,-(sp)
	pea G_OFF(a5)
	.word _GetScrap
	move.l (sp)+,d0
	move.l d0,G_RECORD+16(a5)
	tst.l G_OFF(a5)
	bne 3f
	cmp.l #6,d0
	bne 2f
	move.l G_HAND(a5),a0
	move.l (a0),a0
	move.l (a0),G_RECORD+20(a5)
	move.w 4(a0),G_RECORD+24(a5)
2:
	clr.l -(sp)
	.word _ZeroScrap
	tst.l (sp)+
	bne 3f
	clr.l -(sp)
	move.l #9,-(sp)
	move.l #0x54455854,-(sp)
	pea legacy(pc)
	.word _PutScrap
	tst.l (sp)+
	bne 3f
	move.w LM_SCRAP_COUNT,d0
	sub.w G_RECORD+10(a5),d0
	move.w d0,G_RECORD+26(a5)
3:
	bsr clear_pb
	.word _HCreate
	tst.w d0
	beq 4f
	cmp.w #DUP_FN_ERR,d0
	bne 5f
4:
	bsr clear_pb
	move.b #FS_WR_PERM,IO_PERMSSN(a0)
	.word _HOpen
	tst.w d0
	bne 5f
	lea G_PB(a5),a0
	lea G_RECORD(a5),a1
	move.l a1,IO_BUFFER(a0)
	move.l #SIZE,IO_REQCOUNT(a0)
	move.w #FS_FROM_START,IO_POSMODE(a0)
	.word _Write
	lea G_PB(a5),a0
	.word _Close
5:
	.word _ExitToShell

clear_pb:
	lea G_PB(a5),a0
	move.l a0,a1
	moveq #PB_SIZE / 4 - 1,d0
6:	clr.l (a1)+
	dbra d0,6b
	lea result_name(pc),a1
	move.l a1,IO_NAMEPTR(a0)
	rts

legacy:
	.byte 'c','a','f',0x8e,13,'n','e','x','t'
result_name:
	.byte 11
	.ascii "SCP2.result"
	.even
