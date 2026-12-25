| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the own-port fixture: a pure 68k application that opens a GrafPort in its own storage (OpenPort), gives it text and rectangle
| procedures of its own (grafProcs), makes a TextEdit record while that port is current, makes its window current again and inserts text:
| TextEdit draws into the record's inPort through the port's procedures, which find the port in thePort and the pen in the port's record.
| Then the port's grafProcs field gets a value that is not the address of readable memory, as when the record of a port that was never
| closed is memory the program uses for something else, and the program makes more traps.
| Writes the result record to the file "PORTPROCS1.result" and calls _ExitToShell.
	.include "portprocs1.inc"
	.text
seg1_start:
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)
	clr.w G_TEXTCALLS(a5)
	clr.w G_RECTCALLS(a5)
	clr.w G_SAMEPORT(a5)
	clr.l G_PEN(a5)

	pea G_QD_THEPORT(a5)
	.word _InitGraf
	.word _InitFonts
	.word _InitWindows
	.word _InitMenus
	.word _TEInit
	clr.l -(sp)
	.word _InitDialogs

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

	| OpenPort(@port) makes it current; SetStdProcs(@procs), our text and rectangle procedures, port.grafProcs = @procs
	pea G_PORT(a5)
	.word _OpenPort
	pea G_PROCS(a5)
	.word _SetStdProcs
	lea myText(pc),a0
	move.l a0,G_PROCS + P_TEXT(a5)
	lea myRect(pc),a0
	move.l a0,G_PROCS + P_RECT(a5)
	lea G_PROCS(a5),a0
	move.l a0,G_PORT + GRAFPROCS(a5)

	| te = TENew(dest, view), in the program's port
	clr.l -(sp)
	pea terect(pc)
	pea terect(pc)
	.word _TENew
	move.l (sp)+,G_TE(a5)
	beq done
	move.l G_TE(a5),a0
	move.l (a0),a0
	lea G_PORT(a5),a1
	cmp.l TE_INPORT(a0),a1
	bne 2f
	move.w #1,G_RECORD + R_INPORT(a5)
2:
	| the window is current while TextEdit draws into its own port
	move.l G_WIN(a5),-(sp)
	.word _SetPort
	clr.w G_TEXTCALLS(a5)
	clr.w G_RECTCALLS(a5)
	clr.l G_PEN(a5)
	pea string(pc)
	move.l #2,-(sp)
	move.l G_TE(a5),-(sp)
	.word _TEInsert
	move.w G_TEXTCALLS(a5),G_RECORD + R_TEXTCALLS(a5)
	move.w G_RECTCALLS(a5),G_RECORD + R_RECTCALLS(a5)
	move.w G_SAMEPORT(a5),G_RECORD + R_SAMEPORT(a5)
	move.l G_PEN(a5),G_RECORD + R_PEN(a5)

	pea G_PORT(a5)
	.word _SetPort
	pea G_GOT(a5)
	.word _GetPort
	lea G_PORT(a5),a0
	cmp.l G_GOT(a5),a0
	bne 3f
	move.w #1,G_RECORD + R_GETPORT(a5)
3:
	move.l G_TE(a5),-(sp)
	.word _TEDispose
	move.l G_WIN(a5),-(sp)
	.word _SetPort
	| the port is not current and not closed; its record now holds something else where grafProcs was
	move.l #STRAY,G_PORT + GRAFPROCS(a5)
	move.l G_WIN(a5),-(sp)
	.word _SetPort
	pea terect(pc)
	.word _EraseRect
	pea terect(pc)
	.word _FrameRect
	move.w #1,G_RECORD + R_STRAY(a5)
	clr.l G_PORT + GRAFPROCS(a5)
	pea G_PORT(a5)
	.word _ClosePort
	move.l G_WIN(a5),-(sp)
	.word _DisposeWindow
done:
	bsr write_result
	.word _ExitToShell

| PROCEDURE myRect(verb: GrafVerb; r: Rect): counts the call and calls StdRect
myRect:
	addq.w #1,G_RECTCALLS(a5)
	move.w 8(sp),-(sp)
	move.l 6(sp),-(sp)
	.word _StdRect
	move.l (sp)+,a0
	addq.l #6,sp
	jmp (a0)

| PROCEDURE myText(byteCount: INTEGER; textAddr: Ptr; numer, denom: Point): counts the call, notes whether thePort is the program's port
| and, on the first call, the pen of its record; calls StdText with the same parameters.
myText:
	addq.w #1,G_TEXTCALLS(a5)
	lea G_PORT(a5),a0
	cmp.l G_QD_THEPORT(a5),a0
	bne 4f
	move.w #1,G_SAMEPORT(a5)
4:	cmp.w #1,G_TEXTCALLS(a5)
	bne 5f
	move.l G_PORT + PNLOC(a5),G_PEN(a5)
5:	move.w 16(sp),-(sp)
	move.l 14(sp),-(sp)
	move.l 14(sp),-(sp)
	move.l 14(sp),-(sp)
	.word _StdText
	move.l (sp)+,a0
	lea 14(sp),sp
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
terect:		.word 20, 30, 80, 200
title:		.byte 4
		.ascii "Test"
string:		.ascii "AB"
	.even
result_name:	.byte 17
	.ascii "PORTPROCS1.result"
