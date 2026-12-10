| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the Scrap Manager fixture: reads the scrap as it finds it (another program may have put text there), clears it, puts two
| flavors, reads the record InfoScrap returns, gets a flavor into a handle, asks for the length of one that is there and of one that is
| not, and calls LoadScrap and UnloadScrap. The result record goes to the file "SCP1.result".
	.include "scrap1.inc"
	.text
seg1_start:
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)

	| a handle the scrap goes into
	clr.l d0
	move.l #64,d0
	.word _NewHandle
	move.l a0,G_HAND(a5)

	| the scrap as it was found: GetScrap('TEXT') into the handle
	clr.l -(sp)
	move.l G_HAND(a5),-(sp)
	move.l #0x54455854,-(sp)		| 'TEXT'
	pea G_OFF(a5)
	.word _GetScrap
	move.l (sp)+,G_RECORD + R_PRE_LEN(a5)
	tst.l G_RECORD + R_PRE_LEN(a5)
	ble 2f
	move.l G_HAND(a5),a0
	move.l (a0),a0
	move.l (a0),G_RECORD + R_PRE_DATA(a5)
2:	clr.l -(sp)
	.word _InfoScrap
	move.l (sp)+,a0
	move.l (a0),G_RECORD + R_INFO_SIZE(a5)
	move.w 8(a0),d3			| scrapCount before ZeroScrap

	| ZeroScrap
	clr.l -(sp)
	.word _ZeroScrap
	move.l (sp)+,G_RECORD + R_ZERO(a5)
	clr.l -(sp)
	.word _InfoScrap
	move.l (sp)+,a0
	move.w 8(a0),d0
	sub.w d3,d0
	move.w d0,G_RECORD + R_ZERO_COUNT(a5)
	move.w 2(a0),G_RECORD + R_ZERO_SIZE(a5)

	| PutScrap('TEXT', 11 bytes) and PutScrap('DATA', 4 bytes)
	clr.l -(sp)
	move.l #11,-(sp)
	move.l #0x54455854,-(sp)
	pea text(pc)
	.word _PutScrap
	move.l (sp)+,G_RECORD + R_PUT1(a5)
	clr.l -(sp)
	move.l #4,-(sp)
	move.l #0x44415441,-(sp)		| 'DATA'
	pea text(pc)
	.word _PutScrap
	move.l (sp)+,G_RECORD + R_PUT2(a5)
	clr.l -(sp)
	.word _InfoScrap
	move.l (sp)+,a0
	move.l (a0),G_RECORD + R_INFO_AFTER(a5)

	| GetScrap('TEXT') into the handle: the 11 bytes
	clr.l -(sp)
	move.l G_HAND(a5),-(sp)
	move.l #0x54455854,-(sp)
	pea G_OFF(a5)
	.word _GetScrap
	move.l (sp)+,G_RECORD + R_GET_LEN(a5)
	move.l G_OFF(a5),G_RECORD + R_GET_OFF(a5)
	move.l G_HAND(a5),a0
	move.l (a0),a0
	move.l (a0),G_RECORD + R_GET_DATA(a5)
	move.l 7(a0),G_RECORD + R_GET_SIZE(a5)

	| the length only (a NIL handle), and a flavor that is not there
	clr.l -(sp)
	clr.l -(sp)
	move.l #0x54455854,-(sp)
	pea G_OFF(a5)
	.word _GetScrap
	move.l (sp)+,G_RECORD + R_GET_NIL(a5)
	clr.l -(sp)
	clr.l -(sp)
	move.l #0x50494354,-(sp)		| 'PICT'
	pea G_OFF(a5)
	.word _GetScrap
	move.l (sp)+,G_RECORD + R_GET_NONE(a5)

	| LoadScrap and UnloadScrap
	clr.l -(sp)
	.word _LoadScrap
	move.l (sp)+,d4
	clr.l -(sp)
	.word _UnloadScrap
	move.l (sp)+,d5
	add.l d5,d4
	move.l d4,G_RECORD + R_LOAD(a5)
	clr.l -(sp)
	.word _InfoScrap
	move.l (sp)+,a0
	move.w 10(a0),G_RECORD + R_STATE(a5)

	bsr write_result
	.word _ExitToShell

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
text:		.ascii "Hello scrap"
	.even
result_name:	.byte 11
	.ascii "SCP1.result"
