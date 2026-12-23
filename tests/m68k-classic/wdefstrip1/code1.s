| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the menu strip fixture wdefstrip1: a 68k application that is aware of other programs, so its windows are windows of the
| window system, and the menu bar is drawn in its windows. A window whose definition function is the program's own (one of its 'WDEF'
| resources, or one it stores in windowDefProc of the window's record, Inside Macintosh: Macintosh Toolbox Essentials, "The Window
| Record") is not a document window of the system, so it does not carry the menu bar. The program makes window B of its own 'WDEF' 128
| and document window A in front of it, and records the height between the top of each window's structure and of its content; then it
| stores a definition of its own in A's windowDefProc, records A's again, and stores A's own back. Window C, made without storage of
| the program's (its record is the system's), gets a definition of its own the same way. What it finds goes to "WDSTRIP1.result".
	.include "wdefstrip1.inc"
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
	| a menu bar with one menu
	clr.l -(sp)
	move.w #128,-(sp)
	pea menu_title(pc)
	.word _NewMenu
	move.l (sp),a3
	pea menu_items(pc)
	.word _AppendMenu
	move.l a3,-(sp)
	clr.w -(sp)
	.word _InsertMenu
	.word _DrawMenuBar

	| B: the program's own definition (WDEF 128: window definition ID 128 * 16), visible
	clr.l -(sp)
	pea G_WINDOW_B(a5)
	pea rect_b(pc)
	pea title(pc)
	move.w #0x0100,-(sp)
	move.w #128*16,-(sp)
	move.l #-1,-(sp)
	clr.w -(sp)
	clr.l -(sp)
	.word _NewWindow
	tst.l (sp)+
	beq done
	| A: a document window (noGrowDocProc), in front
	clr.l -(sp)
	pea G_WINDOW_A(a5)
	pea rect_a(pc)
	pea title(pc)
	move.w #0x0100,-(sp)
	move.w #4,-(sp)
	move.l #-1,-(sp)
	clr.w -(sp)
	clr.l -(sp)
	.word _NewWindow
	tst.l (sp)+
	beq done
	move.w #1,G_RECORD + R_STAGE(a5)
	bsr settle
	lea G_WINDOW_A(a5),a2
	bsr gap
	move.w d0,G_RECORD + R_GAP_A(a5)
	lea G_WINDOW_B(a5),a2
	bsr gap
	move.w d0,G_RECORD + R_GAP_B(a5)
	move.w #2,G_RECORD + R_STAGE(a5)

	| a definition of its own in A's windowDefProc: a handle with the code of WDEF 128
	move.l G_WINDOW_A + W_DEF_PROC(a5),G_SAVED_DEF(a5)
	moveq #12,d0
	.word _NewHandle
	move.l a0,d0
	beq done
	move.l (a0),a1
	lea wdef_code(pc),a2
	moveq #12 / 2 - 1,d1
1:	move.w (a2)+,(a1)+
	dbra d1,1b
	move.l a0,G_OWN_DEF(a5)
	move.l a0,G_WINDOW_A + W_DEF_PROC(a5)
	bsr settle
	lea G_WINDOW_A(a5),a2
	bsr gap
	move.w d0,G_RECORD + R_GAP_A_OWN(a5)
	move.w #3,G_RECORD + R_STAGE(a5)

	| A's own definition back
	move.l G_SAVED_DEF(a5),G_WINDOW_A + W_DEF_PROC(a5)
	bsr settle
	lea G_WINDOW_A(a5),a2
	bsr gap
	move.w d0,G_RECORD + R_GAP_A_BACK(a5)
	move.w #4,G_RECORD + R_STAGE(a5)

	| C: a document window without storage of the program's, in front; then a definition of its own in its windowDefProc
	clr.l -(sp)
	clr.l -(sp)
	pea rect_c(pc)
	pea title(pc)
	move.w #0x0100,-(sp)
	move.w #4,-(sp)
	move.l #-1,-(sp)
	clr.w -(sp)
	clr.l -(sp)
	.word _NewWindow
	move.l (sp)+,d0
	beq done
	move.l d0,G_WINDOW_C(a5)
	bsr settle
	move.l G_WINDOW_C(a5),a2
	bsr gap
	move.w d0,G_RECORD + R_GAP_C(a5)
	move.w #5,G_RECORD + R_STAGE(a5)
	move.l G_WINDOW_C(a5),a2
	move.l G_OWN_DEF(a5),W_DEF_PROC(a2)
	bsr settle
	move.l G_WINDOW_C(a5),a2
	bsr gap
	move.w d0,G_RECORD + R_GAP_C_OWN(a5)
	move.w #6,G_RECORD + R_STAGE(a5)
done:
	bsr write_result
	.word _ExitToShell

| a few rounds of the event loop (no event is taken: the mask is 0)
settle:
	moveq #20,d3
1:	clr.b -(sp)
	clr.w -(sp)
	pea G_EVENT(a5)
	.word _GetNextEvent
	addq.l #2,sp
	dbra d3,1b
	rts

| d0: the top of the content region less the top of the structure region of the window record at a2
gap:
	move.l W_CONT_RGN(a2),a0
	bsr region_top
	move.w d0,d4
	move.l W_STRUC_RGN(a2),a0
	bsr region_top
	sub.w d0,d4
	move.w d4,d0
	rts

| d0: the top of the bounding box of the region whose handle is a0
region_top:
	move.l (a0),d0
	.word _StripAddress
	move.l d0,a0
	move.w RGN_BBOX_TOP(a0),d0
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
| the code of WDEF 128 (wdef.s), for the handle the program stores in windowDefProc
wdef_code:
	move.l (sp)+,a0
	lea 12(sp),sp
	clr.l (sp)
	jmp (a0)
rect_a:		.word 120, 40, 240, 300		| top, left, bottom, right
rect_b:		.word 120, 340, 240, 600
rect_c:		.word 280, 40, 400, 300
title:		.byte 1
	.ascii "W"
menu_title:	.byte 4
	.ascii "File"
menu_items:	.byte 4
	.ascii "Quit"
result_name:	.byte 15
	.ascii "WDSTRIP1.result"
