| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the setwincolor1 fixture: SetWinColor on a color window is accepted (Inside Macintosh: Imaging With QuickDraw, Color Window Manager),
| and SetControlColor on a control (Macintosh Toolbox Essentials, Control Manager); window, control and their refCons are as they were. Writes the result record to the file "SETWINCOLOR1.result" and calls _ExitToShell.
	.include "setwincolor1.inc"
	.text
seg1_start:
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)

	lea G_RECT(a5),a0			| 40,40 to 140,240
	move.w #40,(a0)+
	move.w #40,(a0)+
	move.w #140,(a0)+
	move.w #240,(a0)

	clr.l -(sp)				| the WindowPtr
	clr.l -(sp)				| wStorage: NIL
	pea G_RECT(a5)
	pea title(pc)
	clr.w -(sp)				| visible: false
	clr.w -(sp)				| procID: documentProc
	move.l #-1,-(sp)			| behind: in front
	clr.w -(sp)				| goAwayFlag: false
	move.l #0x12345678,-(sp)		| refCon
	.word _NewCWindow
	move.l (sp)+,a3
	move.l a3,G_RECORD + R_WINDOW(a5)
	move.l a3,d0
	beq 2f
	move.l a3,-(sp)				| SetWinColor(window, NIL): the default table
	clr.l -(sp)
	.word _SetWinColor
	clr.l -(sp)				| the ControlHandle
	move.l a3,-(sp)				| a push button of the window, invisible
	pea G_RECT(a5)
	pea title(pc)
	clr.w -(sp)				| visible: false
	clr.w -(sp)				| value
	clr.w -(sp)				| min
	move.w #1,-(sp)				| max
	clr.w -(sp)				| procID: pushButProc
	move.l #0x0badcafe,-(sp)		| refCon
	.word _NewControl
	move.l (sp)+,a4
	move.l a4,-(sp)				| SetControlColor(control, NIL): the default table
	clr.l -(sp)
	.word _SetControlColor
	clr.l -(sp)
	move.l a4,-(sp)
	.word _GetCRefCon
	move.l (sp)+,G_RECORD + R_CREFCON(a5)
	clr.l -(sp)
	move.l a3,-(sp)
	.word _GetWRefCon
	move.l (sp)+,G_RECORD + R_REFCON(a5)
	move.l a3,-(sp)
	.word _DisposeWindow
2:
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
result_name:	.byte 19
	.ascii "SETWINCOLOR1.result"

title:	.byte 1
	.ascii "T"
	.even
