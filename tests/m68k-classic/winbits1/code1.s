| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the window BitMap fixture winbits1: a 68k application that is aware of other programs, so its windows are windows of the window
| system. It makes a window whose content is at 60, 40 on the screen and records what its port says of its pixels: on a Mac a window's portBits
| is the screen's BitMap, with bounds that give the place of the screen in the window (Imaging With QuickDraw, "The GrafPort Record"). A
| program uses that to reach the screen's memory, and compares the base address with qd.screenBits.baseAddr. MBarHeight is the height of the menu
| bar (Inside Macintosh volume I, Menu Manager). What it finds goes to the file "WINBITS1.result".
	.include "winbits1.inc"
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
	move.w LM_MBARHEIGHT,G_RECORD + R_MBAR(a5)

	clr.l -(sp)			| the result: the WindowPtr
	clr.l -(sp)			| wStorage
	pea rect_window(pc)
	pea title(pc)
	move.w #0x0100,-(sp)		| visible
	move.w #2,-(sp)			| plainDBox
	move.l #-1,-(sp)		| in front
	clr.w -(sp)			| no close box
	clr.l -(sp)			| refCon
	.word _NewWindow
	move.l (sp)+,a3
	move.l a3,d0
	beq 2f
	move.w #1,G_RECORD + R_WINDOW(a5)
	move.l 2(a3),d0			| portBits.baseAddr
	cmp.l G_SB_BASE(a5),d0
	bne.s 1f
	move.w #1,G_RECORD + R_SAMEBASE(a5)
1:	move.w 6(a3),G_RECORD + R_ROWBYTES(a5)
	move.w G_SB_ROWBYTES(a5),G_RECORD + R_SB_ROWBYTES(a5)
	move.l 8(a3),G_RECORD + R_BOUNDS(a5)
	move.l 12(a3),G_RECORD + R_BOUNDS + 4(a5)
	move.l a3,-(sp)
	.word _SetPort
	clr.l G_POINT(a5)
	pea G_POINT(a5)
	.word _LocalToGlobal
	move.l G_POINT(a5),G_RECORD + R_GLOBAL(a5)
2:	move.w #1,G_RECORD + R_STAGE(a5)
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
rect_window:	.word 60, 40, 160, 240		| top, left, bottom, right
title:		.byte 0, 0
result_name:	.byte 15
	.ascii "WINBITS1.result"
