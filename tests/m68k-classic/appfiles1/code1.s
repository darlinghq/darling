| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the appfiles1 fixture: a program that takes no high-level events reads the files it was opened with from its application
| parameters (AppParmHandle: Inside Macintosh volume II, "The Segment Loader"), opens each by its working directory and name, reads its
| first bytes and writes "APPFILES1.result".
	.include "appfiles1.inc"
	.text
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)

	movea.l AppParmHandle,a0
	movea.l (a0),a3			| a3: the Finder information
	move.w (a3)+,G_RECORD + R_MESSAGE(a5)
	move.w (a3)+,d3			| the number of files
	move.w d3,G_RECORD + R_COUNT(a5)
	cmp.w #MAX_ITEMS,d3
	ble 2f
	moveq #MAX_ITEMS,d3
2:	lea G_RECORD + R_FIRST(a5),a2
	bra next
item:
	move.l 2(a3),I_TYPE(a2)
	lea 8(a3),a0			| the name, after vRefNum, fType and versNum
	lea I_NAME(a2),a1
	moveq #0,d0
	move.b (a0),d0
3:	move.b (a0)+,(a1)+
	dbra d0,3b

	bsr clear_pb
	lea 8(a3),a0
	move.l a0,G_PB + IO_NAMEPTR(a5)
	move.w (a3),G_PB + IO_VREFNUM(a5)
	move.b #FS_RD_PERM,G_PB + IO_PERMSSN(a5)
	lea G_PB(a5),a0
	.word _HOpen
	move.w d0,I_OPEN(a2)
	bne 4f
	lea I_TEXT(a2),a0
	move.l a0,G_PB + IO_BUFFER(a5)
	move.l #8,G_PB + IO_REQCOUNT(a5)
	move.w #FS_FROM_START,G_PB + IO_POSMODE(a5)
	clr.l G_PB + IO_POSOFFSET(a5)
	lea G_PB(a5),a0
	.word _Read
	lea G_PB(a5),a0
	.word _Close
4:	moveq #0,d0			| the next record: the name takes an even number of bytes
	move.b 8(a3),d0
	addq.w #2,d0
	and.w #0xfffe,d0
	lea 8(a3,d0.w),a3
	lea ITEM_SIZE(a2),a2
next:
	dbra d3,item

	bsr clear_pb
	bsr set_name
	lea G_PB(a5),a0
	.word _HCreate
	tst.w d0
	beq 1f
	cmp.w #DUP_FN_ERR,d0
	bne finish
1:	bsr clear_pb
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
result_name:	.byte 16
	.ascii "APPFILES1.result"
