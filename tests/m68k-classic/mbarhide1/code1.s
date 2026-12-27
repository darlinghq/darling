| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the menu bar fixture mbarhide1. A program hides the menu bar by setting the low-memory global MBarHeight to 0 and shows it again
| by giving it the height back. With a window over the whole screen, a menu and its command key, the program records in each state what
| FindWindow says of a point in the bar's place and what MenuKey gives for the key.
	.include "mbarhide1.inc"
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
	.word _InitFonts
	.word _InitWindows
	.word _InitMenus
	.word _TEInit
	clr.l -(sp)
	.word _InitDialogs
	move.w #1,G_RECORD + R_STAGE(a5)

	clr.l -(sp)
	move.w #MENU_ID,-(sp)
	pea menu_title(pc)
	.word _NewMenu
	move.l (sp)+,d3
	move.l d3,-(sp)
	pea menu_items(pc)
	.word _AppendMenu
	move.l d3,-(sp)
	clr.w -(sp)
	.word _InsertMenu
	.word _DrawMenuBar

	lea G_RECT(a5),a0
	clr.l (a0)+
	move.l #(480 << 16) + 640,(a0)
	clr.l -(sp)
	clr.l -(sp)
	pea G_RECT(a5)
	pea title(pc)
	move.w #0x0100,-(sp)		| visible
	move.w #2,-(sp)			| plainDBox
	move.l #-1,-(sp)
	clr.w -(sp)
	clr.l -(sp)
	.word _NewCWindow
	move.l (sp)+,G_WINDOW(a5)

	move.w #2,G_RECORD + R_STAGE(a5)
	lea G_RECORD + R_STATES(a5),a3
	bsr state
	clr.w MBARHEIGHT
	lea G_RECORD + R_STATES + STATE_LENGTH(a5),a3
	bsr state
	move.w #20,MBARHEIGHT
	lea G_RECORD + R_STATES + 2 * STATE_LENGTH(a5),a3
	bsr state
	move.w #3,G_RECORD + R_STAGE(a5)
	bsr write_result
	.word _ExitToShell

| the state at a3: Button lets the system see what the program wrote
state:
	subq.l #2,sp
	.word _Button
	addq.l #2,sp
	move.w MBARHEIGHT,S_HEIGHT(a3)
	clr.l G_FOUND(a5)
	subq.l #2,sp
	move.l #BAR_POINT,-(sp)
	pea G_FOUND(a5)
	.word _FindWindow
	move.w (sp)+,S_PART(a3)
	move.l G_FOUND(a5),d0
	cmp.l G_WINDOW(a5),d0
	bne 1f
	move.w #1,S_OURS(a3)
1:	clr.l -(sp)
	move.w #'q',-(sp)
	.word _MenuKey
	move.l (sp)+,S_KEY(a3)
	clr.w -(sp)
	.word _HiliteMenu
	rts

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
result_name:	.byte 16
	.ascii "MBARHIDE1.result"

	.even
title:	.byte 0, 0
menu_title:	.byte 4
	.ascii "File"
	.even
menu_items:	.byte 6
	.ascii "Quit/Q"
