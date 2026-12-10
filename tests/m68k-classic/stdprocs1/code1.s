| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the bottleneck procedures fixture: a pure 68k application that customizes QuickDraw. It makes a window, fills a QDProcs record
| with SetStdProcs, replaces the text, line and rectangle procedures with routines of its own that count their calls and then call the
| standard procedures (through the Std* traps, and through the address SetStdProcs stored), stores the record in the port's grafProcs, and
| draws with FrameRect, PaintRect, EraseRect, DrawString and LineTo. It then sets a user item procedure of a dialog with SetDialogItem, which
| DrawDialog and UpdateDialog call, and round-trips a control's action procedure through SetControlAction and GetControlAction. Writes the
| result record to the file "STDPROCS1.result" and calls _ExitToShell.
	.include "stdprocs1.inc"
	.text
seg1_start:
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)
	clr.w G_RECTCALLS(a5)
	clr.w G_TEXTCALLS(a5)
	clr.w G_LINECALLS(a5)
	clr.w G_VERBS(a5)
	clr.w G_USERCALLS(a5)

	pea G_QD_THEPORT(a5)
	.word _InitGraf
	.word _InitFonts
	.word _InitWindows
	.word _InitMenus
	.word _TEInit
	clr.l -(sp)
	.word _InitDialogs

	| win = NewWindow(NIL, @bounds, @title, TRUE, documentProc, (WindowPtr)-1, FALSE, 0); SetPort(win)
	clr.l -(sp)
	clr.l -(sp)
	pea bounds(pc)
	pea title(pc)
	move.b #1,-(sp)
	clr.w -(sp)
	move.l #-1,-(sp)
	clr.b -(sp)
	clr.l -(sp)
	.word _NewWindow
	move.l (sp)+,G_WIN(a5)
	beq done
	move.l G_WIN(a5),-(sp)
	.word _SetPort

	| SetStdProcs(@procs): every field is the address of the standard procedure's trap
	lea G_PROCS(a5),a0
	moveq #PROCS_SIZE / 4 - 1,d0
2:	clr.l (a0)+
	dbra d0,2b
	pea G_PROCS(a5)
	.word _SetStdProcs
	move.l G_PROCS + P_RECT(a5),G_STDRECT(a5)
	move.l #0xA0,d0			| the trap number of StdRect
	.word _GetTrapAddress
	cmp.l G_STDRECT(a5),a0
	bne 3f
	move.w #1,G_RECORD + R_STDEQ(a5)
3:
	| the text, line and rectangle procedures are ours, the others stay the standard ones
	lea myText(pc),a0
	move.l a0,G_PROCS + P_TEXT(a5)
	lea myLine(pc),a0
	move.l a0,G_PROCS + P_LINE(a5)
	lea myRect(pc),a0
	move.l a0,G_PROCS + P_RECT(a5)
	move.l G_WIN(a5),a0
	lea G_PROCS(a5),a1
	move.l a1,104(a0)		| thePort^.grafProcs

	| FrameRect, PaintRect and EraseRect each go through the rectangle procedure; the one for EraseRect does not draw
	pea rect1(pc)
	.word _FrameRect
	pea rect1(pc)
	.word _PaintRect
	pea rect1(pc)
	.word _EraseRect
	move.w G_RECTCALLS(a5),G_RECORD + R_RECTCALLS(a5)
	move.w G_VERBS(a5),G_RECORD + R_VERBS(a5)
	move.l G_LASTRECT(a5),G_RECORD + R_LASTTOP(a5)

	| MoveTo(5, 5); DrawString('AB') goes through the text procedure, which the standard one moves the pen for
	move.w #5,-(sp)
	move.w #5,-(sp)
	.word _MoveTo
	pea string(pc)
	.word _DrawString
	move.w G_TEXTCALLS(a5),G_RECORD + R_TEXTCALLS(a5)
	move.w G_LASTCOUNT(a5),G_RECORD + R_COUNT(a5)
	move.w G_LASTCHAR(a5),G_RECORD + R_CHAR(a5)
	move.l G_WIN(a5),a0
	move.w 50(a0),G_RECORD + R_PENTEXT(a5)		| pnLoc.h
	move.w #40,-(sp)
	move.w #30,-(sp)
	.word _LineTo
	move.l G_WIN(a5),a0
	move.l 48(a0),G_RECORD + R_PENLINE(a5)		| pnLoc (v, h)
	move.w G_LINECALLS(a5),G_RECORD + R_LINECALLS(a5)

	| the port gives back what was stored
	move.l G_WIN(a5),a0
	lea G_PROCS(a5),a1
	cmp.l 104(a0),a1
	bne 4f
	move.w #1,G_RECORD + R_ROUND(a5)
4:
	| grafProcs NIL: the standard procedures again, ours are not called
	clr.l 104(a0)
	move.w #5,-(sp)
	move.w #5,-(sp)
	.word _MoveTo
	pea string(pc)
	.word _DrawString
	move.w G_TEXTCALLS(a5),G_RECORD + R_AFTER(a5)
	move.l G_WIN(a5),a0
	move.w 50(a0),G_RECORD + R_PENAFTER(a5)

	| dlg = GetNewDialog(128, NIL, -1): its item 1 is a user item; SetDialogItem gives it a procedure, DrawDialog and UpdateDialog call it
	clr.l -(sp)
	move.w #128,-(sp)
	clr.l -(sp)
	move.l #-1,-(sp)
	.word _GetNewDialog
	move.l (sp)+,G_DLG(a5)
	beq done
	move.l G_DLG(a5),-(sp)
	move.w #1,-(sp)
	clr.w -(sp)			| userItem
	pea userProc(pc)
	pea itemrect(pc)
	.word _SetDialogItem
	move.l G_DLG(a5),-(sp)
	.word _DrawDialog
	move.l G_DLG(a5),a0
	move.l G_DLG(a5),-(sp)
	move.l 24(a0),-(sp)		| the dialog's visRgn
	.word _UpdateDialog
	move.w G_USERCALLS(a5),G_RECORD + R_USERCALLS(a5)
	move.w G_USERITEM(a5),G_RECORD + R_USERITEM(a5)
	move.l G_USERDLG(a5),d0
	cmp.l G_DLG(a5),d0
	bne 5f
	move.w #1,G_RECORD + R_USERDLGEQ(a5)
5:
	| ctl = GetNewControl(128, dlg); SetControlAction(ctl, action1); GetControlAction(ctl) is action1; NIL and -1 come back as themselves
	clr.l -(sp)
	move.w #128,-(sp)
	move.l G_DLG(a5),-(sp)
	.word _GetNewControl
	move.l (sp)+,G_CTL(a5)
	beq 6f
	move.l G_CTL(a5),-(sp)
	pea action1(pc)
	.word _SetControlAction
	clr.l -(sp)
	move.l G_CTL(a5),-(sp)
	.word _GetControlAction
	lea action1(pc),a0
	cmp.l (sp)+,a0
	bne 7f
	move.w #1,G_RECORD + R_GCA(a5)
7:	move.l G_CTL(a5),-(sp)
	clr.l -(sp)
	.word _SetControlAction
	clr.l -(sp)
	move.l G_CTL(a5),-(sp)
	.word _GetControlAction
	tst.l (sp)+
	bne 8f
	move.w #1,G_RECORD + R_GCANIL(a5)
8:	move.l G_CTL(a5),-(sp)
	move.l #-1,-(sp)
	.word _SetControlAction
	clr.l -(sp)
	move.l G_CTL(a5),-(sp)
	.word _GetControlAction
	cmp.l #-1,(sp)+
	bne 6f
	move.w #1,G_RECORD + R_GCAM1(a5)
6:
	move.l G_DLG(a5),-(sp)
	.word _DisposeDialog
	move.l G_WIN(a5),-(sp)
	.word _DisposeWindow
done:
	bsr write_result
	.word _ExitToShell

| PROCEDURE myRect(verb: GrafVerb; r: Rect): counts the call, notes the verb and the rectangle. EraseRect is swallowed; PaintRect calls
| the standard procedure at the address SetStdProcs stored, FrameRect through the StdRect trap. On entry: the return address, the
| rectangle's address, the verb (a byte in the high half of a word).
myRect:
	addq.w #1,G_RECTCALLS(a5)
	move.l 4(sp),a0
	moveq #0,d0
	move.b 8(sp),d0
	move.w d0,G_LASTVERB(a5)
	moveq #1,d1
	lsl.w d0,d1
	or.w d1,G_VERBS(a5)
	move.l (a0),G_LASTRECT(a5)
	move.l 4(a0),G_LASTRECT + 4(a5)
	cmp.w #2,d0
	beq.s rect_done
	move.w 8(sp),-(sp)		| the verb again, as it was given
	move.l 6(sp),-(sp)		| the rectangle: now at 4 + 2 (the verb) = 6
	cmp.w #1,d0
	beq.s rect_paint
	.word _StdRect
	bra.s rect_done
rect_paint:
	move.l G_STDRECT(a5),a0
	jsr (a0)
rect_done:
	move.l (sp)+,a0
	addq.l #6,sp
	jmp (a0)

| PROCEDURE myText(byteCount: INTEGER; textAddr: Ptr; numer, denom: Point): counts the call, notes the count and the first character, calls
| StdText with the same parameters.
myText:
	addq.w #1,G_TEXTCALLS(a5)
	move.w 16(sp),G_LASTCOUNT(a5)
	move.l 12(sp),a0
	moveq #0,d0
	move.b (a0),d0
	move.w d0,G_LASTCHAR(a5)
	move.w 16(sp),-(sp)
	move.l 14(sp),-(sp)
	move.l 14(sp),-(sp)
	move.l 14(sp),-(sp)
	.word _StdText
	move.l (sp)+,a0
	lea 14(sp),sp
	jmp (a0)

| PROCEDURE myLine(newPt: Point): counts the call and calls StdLine
myLine:
	addq.w #1,G_LINECALLS(a5)
	move.l 4(sp),-(sp)
	.word _StdLine
	move.l (sp)+,a0
	addq.l #4,sp
	jmp (a0)

| PROCEDURE userProc(theDialog: DialogPtr; itemNo: INTEGER): the user item's drawing; counts the call, notes the item and the dialog, and
| paints a rectangle in the dialog's port
userProc:
	addq.w #1,G_USERCALLS(a5)
	move.w 4(sp),G_USERITEM(a5)
	move.l 6(sp),G_USERDLG(a5)
	pea itemrect(pc)
	.word _PaintRect
	move.l (sp)+,a0
	addq.l #6,sp
	jmp (a0)

| PROCEDURE action1(control: ControlHandle; part: INTEGER): never called, only compared
action1:
	move.l (sp)+,a0
	addq.l #6,sp
	jmp (a0)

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
bounds:		.word 60, 60, 260, 360
rect1:		.word 30, 40, 70, 120
itemrect:	.word 20, 20, 60, 100
title:		.byte 4
		.ascii "Test"
string:		.byte 2
		.ascii "AB"
	.even
result_name:	.byte 16
	.ascii "STDPROCS1.result"
