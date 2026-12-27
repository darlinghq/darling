| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the cdef1 fixture: main. Makes a window and a control whose definition function is 'CDEF' 128 (cdef.s; the definition ID of
| NewControl's procID is 128 * 16 plus the variation code 3), reads the control record through the handle, finds and tests the control,
| changes its value, highlights it and disposes of it, then writes the 84-byte result record to the file "CDEF1.result" in the default
| directory and calls _ExitToShell. Macintosh Toolbox Essentials, Control Manager.
	.include "cdef1.inc"
	.text
seg1_start:
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	lea G_COUNTERS(a5),a0
	moveq #CNT_SIZE / 4 - 1,d0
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
	move.l G_WINDOW(a5),-(sp)
	.word _SetPort			| the window's port is current: qd.thePort is what the application sees it as
	move.l G_QD_THEPORT(a5),G_RECORD + R_WINDOW(a5)
	| NewControl(window, bounds, "Cd", visible, 7, 3, 9, CDEF_ID * 16 + 3, @counters)
	clr.l -(sp)
	move.l G_WINDOW(a5),-(sp)
	pea ctl_bounds(pc)
	pea ctl_title(pc)
	move.w #0x0100,-(sp)
	move.w #7,-(sp)
	move.w #3,-(sp)
	move.w #9,-(sp)
	move.w #CDEF_ID * 16 + 3,-(sp)
	lea G_COUNTERS(a5),a0
	move.l a0,-(sp)
	.word _NewControl
	move.l (sp)+,G_CTL(a5)
	beq 9f
	move.l G_CTL(a5),G_RECORD + R_CTL(a5)
	| what the control record holds: the control is a handle to it
	move.l G_CTL(a5),a0
	move.l (a0),a0
	move.l a0,G_RECORD + R_DEREF(a5)
	beq 9f
	move.l 8(a0),G_RECORD + R_RECT(a5)
	move.l 12(a0),G_RECORD + R_RECT + 4(a5)
	move.b 16(a0),G_RECORD + R_VIS(a5)
	move.b 17(a0),G_RECORD + R_HILITE(a5)
	move.w 18(a0),G_RECORD + R_VALUE(a5)
	move.w 20(a0),G_RECORD + R_MIN(a5)
	move.w 22(a0),G_RECORD + R_MAX(a5)
	move.l 36(a0),G_RECORD + R_REFCON(a5)
	move.l 40(a0),G_RECORD + R_TITLE(a5)
	move.l 44(a0),G_RECORD + R_TITLE + 4(a5)
	move.l 28(a0),G_RECORD + R_DATA(a5)
	| FindControl at a point in the control (v 20, h 50), and at one outside it
	move.l #0x00140032,d6
	bsr find_control
	move.w d0,G_RECORD + R_IN(a5)
	move.l #0x00640064,d6
	bsr find_control
	move.w d0,G_RECORD + R_OUT(a5)
	| TestControl(control, point)
	clr.w -(sp)
	move.l G_CTL(a5),-(sp)
	move.l #0x00140032,-(sp)
	.word _TestControl
	move.w (sp)+,G_RECORD + R_TEST(a5)
	| SetControlValue(control, 8), then the value again through GetControlValue and through the record
	move.l G_CTL(a5),-(sp)
	move.w #8,-(sp)
	.word _SetControlValue
	clr.w -(sp)
	move.l G_CTL(a5),-(sp)
	.word _GetControlValue
	move.w (sp)+,G_RECORD + R_NEWVALUE(a5)
	move.l G_CTL(a5),a0
	move.l (a0),a0
	move.w 18(a0),G_RECORD + R_AFTER_VALUE(a5)
	| HiliteControl(control, 5)
	move.l G_CTL(a5),-(sp)
	move.w #5,-(sp)
	.word _HiliteControl
	| DisposeControl(control)
	move.l G_CTL(a5),-(sp)
	.word _DisposeControl
	lea G_COUNTERS(a5),a0
	lea G_RECORD + R_COUNTERS(a5),a1
	moveq #CNT_SIZE / 4 - 1,d0
1:	move.l (a0)+,(a1)+
	dbra d0,1b
	bra 9f

| FindControl(point in d6, the window, @G_FOUND): the part code in d0
find_control:
	clr.l G_FOUND(a5)
	clr.w -(sp)
	move.l d6,-(sp)
	move.l G_WINDOW(a5),-(sp)
	pea G_FOUND(a5)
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
ctl_bounds:	.word 10, 10, 40, 90
ctl_title:	.byte 2
	.ascii "Cd"
	.even
result_name:	.byte 12
	.ascii "CDEF1.result"
