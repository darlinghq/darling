| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the System resources fixture: a classic application that asks the Resource Manager for what a System file holds, the
| Standard File dialog templates DLOG -3999 (putDlgID) and -4000 (getDlgID) and the pattern list PAT# 0, with GetResource (the whole
| chain) and with Get1Resource (the current resource file, which is the application's own, not the System file). It writes the
| handles and the rectangles to the file "SYR1.result" in its folder.
	.include "sysres1.inc"
	.text
seg1_start:
	.word 0, 1

| GETRES trap, type, id: leaves the handle in a0 and ResErr in d1
	.macro GETRES trap, type, id
	clr.l -(sp)
	move.l #\type,-(sp)
	move.w #\id,-(sp)
	.word \trap
	move.l (sp)+,a0
	move.w LM_ResErr,d1
	.endm

main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)

	| GetResource('DLOG', -3999) and its rectangle
	GETRES _GetResource, 0x444C4F47, -3999
	move.l a0,G_RECORD + R_GET_PUT(a5)
	lea G_RECORD + R_PUT_RECT(a5),a1
	bsr copy_rect
	| GetResource('DLOG', -4000)
	GETRES _GetResource, 0x444C4F47, -4000
	lea G_RECORD + R_GET_RECT(a5),a1
	bsr copy_rect
	| Get1Resource('DLOG', -3999)
	GETRES _Get1Resource, 0x444C4F47, -3999
	move.l a0,G_RECORD + R_GET1_PUT(a5)
	| GetResource('PAT#', 0) and the first word of its data
	GETRES _GetResource, 0x50415423, 0
	move.l a0,G_RECORD + R_GET_PAT(a5)
	move.l a0,d0
	beq 2f
	move.l (a0),a0
	move.w (a0),G_RECORD + R_PAT_COUNT(a5)
2:	| Get1Resource('PAT#', 0)
	GETRES _Get1Resource, 0x50415423, 0
	move.l a0,G_RECORD + R_GET1_PAT(a5)
	move.w d1,G_RECORD + R_GET1_ERR(a5)
	| GetResource('DLOG', -3998): no file has it
	GETRES _GetResource, 0x444C4F47, -3998
	move.l a0,G_RECORD + R_GET_MISSING_H(a5)
	move.w d1,G_RECORD + R_GET_MISSING(a5)

	bsr write_result
	.word _ExitToShell

| copy_rect: the rectangle at the start of the data of the DLOG handle a0 to (a1), if the handle is not NIL
copy_rect:
	move.l a0,d0
	beq 1f
	move.l (a0),a0
	move.l (a0)+,(a1)+
	move.l (a0),(a1)
1:	rts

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
result_name:	.byte 11
	.ascii "SYR1.result"
