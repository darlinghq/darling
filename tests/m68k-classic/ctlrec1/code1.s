| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the ctlrec1 fixture: main. Makes a check box and uses it through the Control Manager and through its record. Writes the 32-byte result record to the file "CTLREC1.result" in the default
| directory, then _ExitToShell.
	.include "ctlrec1.inc"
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
	| NewControl(window, bounds, "OK", visible, 0, 0, 1, checkBoxProc, 0x12345678)
	clr.l -(sp)
	move.l G_WINDOW(a5),-(sp)
	pea box_bounds(pc)
	pea btn_title(pc)
	move.w #0x0100,-(sp)
	clr.w -(sp)
	clr.w -(sp)
	move.w #1,-(sp)
	move.w #1,-(sp)
	move.l #0x12345678,-(sp)
	.word _NewControl
	move.l (sp)+,G_CTL(a5)
	beq 9f
	| the record as NewControl left it
	bsr record
	move.l 36(a0),G_RECORD + R_RFCON(a5)
	move.l 8(a0),G_RECORD + R_TOPLEFT(a5)
	| the program writes contrlRfCon; GetControlReference answers it
	move.l #0x0BADCAFE,36(a0)
	clr.l -(sp)
	move.l G_CTL(a5),-(sp)
	.word _GetCRefCon
	move.l (sp)+,G_RECORD + R_GOTREFCON(a5)
	| SetControlReference shows in the record
	move.l G_CTL(a5),-(sp)
	move.l #0x00C0FFEE,-(sp)
	.word _SetCRefCon
	bsr record
	move.l 36(a0),G_RECORD + R_SETREFCON(a5)
	| SetControlValue shows in the record
	move.l G_CTL(a5),-(sp)
	move.w #1,-(sp)
	.word _SetCtlValue
	bsr record
	move.w 18(a0),G_RECORD + R_SETVALUE(a5)
	| and the program's write of contrlValue is what GetControlValue answers
	move.w #0,18(a0)
	clr.w -(sp)
	move.l G_CTL(a5),-(sp)
	.word _GetCtlValue
	move.w (sp)+,G_RECORD + R_GOTVALUE(a5)
	bra 9f

| the control record (the master pointer of the ControlHandle) in a0
record:
	move.l G_CTL(a5),a0
	move.l (a0),a0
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
box_bounds:	.word 10, 12, 30, 90
btn_title:	.byte 2
	.ascii "OK"
	.even
result_name:	.byte 14
	.ascii "CTLREC1.result"
