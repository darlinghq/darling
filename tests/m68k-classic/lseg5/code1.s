| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the fixture lseg5: main. Opens the resource file "lseg5more" next to the application, which holds 'CODE' 3, then calls the
| routines of segments 2 (in the application's file) and 3 through the jump table and writes the 32-byte result record to the file
| "LSG5.result" in the default directory. Then _ExitToShell.
	.include "lseg5.inc"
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
	.word _InitCursor

	clr.w -(sp)			| the result
	pea more_name(pc)
	.word _OpenResFile
	move.w (sp)+,G_RECORD + R_WINDOW(a5)

	| the routines of segments 2 and 3 through the jump table: each call loads its segment
	moveq #1,d2
3:	move.l d2,d0
	lsl.l #3,d0
	lea JT_OFFSET + 2(a5),a0
	jsr (a0,d0.l)
	move.w d2,d1
	addq.w #1,d1			| the segment's number
	cmp.w d1,d0
	bne 4f
	add.w d0,G_RECORD + R_SUM(a5)
	addq.w #1,G_RECORD + R_LOADED(a5)
4:	addq.w #1,d2
	cmp.w #SEGMENTS,d2
	ble 3b
	move.w #1,G_RECORD + R_RETURNED(a5)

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
more_name:	.byte 9
	.ascii "lseg5more"
	.even
result_name:	.byte 11
	.ascii "LSG5.result"
