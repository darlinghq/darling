| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the killctl1 fixture: main. Makes two buttons, finds them, kills the window's controls, finds again. Writes the 32-byte result record to the file "KILLCTL1.result" in the default
| directory, then _ExitToShell.
	.include "killctl1.inc"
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
	clr.l -(sp)
	pea G_WSTORE(a5)		| the window's storage
	pea win_bounds(pc)
	pea win_title(pc)
	move.w #0x0100,-(sp)		| visible
	clr.w -(sp)			| documentProc
	move.l #-1,-(sp)
	clr.w -(sp)
	clr.l -(sp)
	.word _NewWindow
	move.l (sp)+,G_WINDOW(a5)
	beq 9f
	| two push buttons
	lea btn1_bounds(pc),a0
	bsr new_button
	lea btn2_bounds(pc),a0
	bsr new_button
	move.l #0x00140032,d6		| the point (v 20, h 50) in the first button
	bsr find_control
	move.w d0,G_RECORD + R_BEFORE1(a5)
	move.l #0x00320032,d6		| (v 50, h 50) in the second
	bsr find_control
	move.w d0,G_RECORD + R_BEFORE2(a5)
	move.l G_WINDOW(a5),-(sp)
	.word _KillControls
	move.l #0x00140032,d6
	bsr find_control
	move.w d0,G_RECORD + R_AFTER1(a5)
	move.l G_CTL(a5),G_RECORD + R_FOUND(a5)
	move.l #0x00320032,d6
	bsr find_control
	move.w d0,G_RECORD + R_AFTER2(a5)
	bra 9f

| NewControl(window, bounds in a0, "OK", visible, 0, 0, 1, pushButProc, 0): the handle is dropped
new_button:
	clr.l -(sp)
	move.l G_WINDOW(a5),-(sp)
	move.l a0,-(sp)
	pea btn_title(pc)
	move.w #0x0100,-(sp)
	clr.w -(sp)
	clr.w -(sp)
	move.w #1,-(sp)
	clr.w -(sp)
	clr.l -(sp)
	.word _NewControl
	addq.l #4,sp
	rts

| FindControl(point in d6, the window, @G_CTL): the part code in d0
find_control:
	clr.l G_CTL(a5)
	clr.w -(sp)
	move.l d6,-(sp)
	move.l G_WINDOW(a5),-(sp)
	pea G_CTL(a5)
	.word _FindControl
	move.w (sp)+,d0
	rts
9:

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
win_bounds:	.word 60, 10, 220, 310		| top, left, bottom, right
win_title:	.byte 4
	.ascii "Test"
btn1_bounds:	.word 10, 10, 30, 90
btn2_bounds:	.word 40, 10, 60, 90
btn_title:	.byte 2
	.ascii "OK"
	.even
result_name:	.byte 15
	.ascii "KILLCTL1.result"
