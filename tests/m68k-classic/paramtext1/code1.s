| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the ParamText fixture paramtext1: ParamText's strings are in handles that the low-memory global DAStrings names, where a program that
| substitutes ^0 to ^3 in text of its own reads them (Inside Macintosh volume I, Dialog Manager, "ParamText"). The program sets them twice and
| copies what the four handles hold to the file "PARAMTEXT1.result".
	.include "paramtext1.inc"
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

	move.w #1,G_RECORD + R_STAGE(a5)
	pea first(pc)
	pea first(pc)
	pea first(pc)
	pea first(pc)
	.word _ParamText
	pea money(pc)			| ^0
	pea empty(pc)			| ^1
	pea name(pc)			| ^2
	clr.l -(sp)			| ^3: NIL
	.word _ParamText

	move.w #2,G_RECORD + R_STAGE(a5)
	lea DAStrings,a1
	lea G_RECORD + R_STRINGS(a5),a2
	moveq #3,d1
2:	move.l (a1)+,d0
	beq 4f
	move.l d0,a0
	movem.l d1/a1,-(sp)
	.word _GetHandleSize
	movem.l (sp)+,d1/a1
	lea G_RECORD + R_SIZES(a5),a3
	moveq #3,d3
	sub.w d1,d3
	move.b d0,0(a3,d3.w)		| the size of the handle
	move.l -4(a1),a0
	move.l (a0),a0
	moveq #0,d2
	move.b (a0),d2			| the length byte and no more than 7 bytes of text
	cmp.w #7,d2
	ble 3f
	moveq #7,d2
3:	move.b (a0)+,(a2)+
	dbra d2,3b
	move.l a2,d0
4:	lea G_RECORD + R_STRINGS(a5),a2
	moveq #3,d0
	sub.w d1,d0
	addq.w #1,d0
	lsl.w #3,d0
	add.w d0,a2
	dbra d1,2b
	move.w #3,G_RECORD + R_STAGE(a5)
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
first:		.byte 3
	.ascii "old"
money:		.byte 5
	.ascii "12.50"
empty:		.byte 0
name:		.byte 3
	.ascii "Ann"
result_name:	.byte 17
	.ascii "PARAMTEXT1.result"
