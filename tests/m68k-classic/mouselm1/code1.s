| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the fixture mouselm1: the low-memory globals of the mouse. It goes through its event loop and reads MTemp, RawMouse, Mouse and
| GetMouse (in global coordinates: the port is the Window Manager's), then moves the cursor by the globals (the point goes into MTemp, RawMouse and
| Mouse, CrsrCouple into CrsrNew), goes through its event loop and reads them again, twice, the second time asking with Button only.
| The record goes to the file "SCRDEPTH1.result". Uses the constants of scrdepth1.
	.include "scrdepth1.inc"
	.set _GetPort, 0xA874
	.set _SetPort, 0xA873
	.set _GetWMgrPort, 0xA910
	.set _GetMouse, 0xA972
	.set _Button, 0xA974
	.set LM_MTEMP, 0x828
	.set LM_RAWMOUSE, 0x82C
	.set LM_MOUSE, 0x830
	.set LM_CRSRNEW, 0x8CE
	.set LM_CRSRCOUPLE, 0x8CF
	.set M_MAGIC, 0			| 'MLM1'
	.set M_FIRST, 4			| 4 points: MTemp, RawMouse, Mouse, GetMouse
	.set M_SECOND, 20		| the same after the cursor went to 100, 120 (v, h) and the event loop
	.set M_THIRD, 36		| the same after it went to 200, 300 and a call of Button
	.set M_COUPLE, 52		| byte: CrsrCouple at the start
	.set M_NEW, 53			| byte: CrsrNew at the end
	.set M_SIZE, 56
	.set _TickCount, 0xA975
	.set M_RECORD_MAGIC, 0x4D4C4D31
	.set G_MREC, -400
	.set G_WPORT, -404

	.text
seg1_start:
	.word 0, 1

	.macro PASSES n
	moveq #\n - 1,d6
1:	clr.w -(sp)
	move.w #-1,-(sp)
	pea G_EVENT(a5)
	.word _GetNextEvent
	addq.l #2,sp
	dbra d6,1b
	.endm

main:
	lea G_MREC(a5),a0
	moveq #M_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #M_RECORD_MAGIC,G_MREC + M_MAGIC(a5)

	pea G_QD_THEPORT(a5)
	.word _InitGraf
	.word _InitFonts
	.word _InitWindows
	.word _InitMenus
	.word _TEInit
	clr.l -(sp)
	.word _InitDialogs
	pea G_WPORT(a5)
	.word _GetWMgrPort
	move.l G_WPORT(a5),-(sp)
	.word _SetPort
	move.b LM_CRSRCOUPLE,G_MREC + M_COUPLE(a5)

	| on Wayland the cursor can be moved only once the window system has said that it is over a window of the program
	clr.l -(sp)
	.word _TickCount
	move.l (sp)+,d7
	add.l #90,d7
2:	PASSES 1
	clr.l -(sp)
	.word _TickCount
	cmp.l (sp)+,d7
	bhi 2b
	lea G_MREC + M_FIRST(a5),a2
	bsr read_mouse
	move.l #(100 << 16) + 120,d3
	bsr put_cursor
	PASSES 10
	lea G_MREC + M_SECOND(a5),a2
	bsr read_mouse
	move.l #(200 << 16) + 300,d3
	bsr put_cursor
	clr.w -(sp)
	.word _Button
	addq.l #2,sp
	lea G_MREC + M_THIRD(a5),a2
	bsr read_mouse
	move.b LM_CRSRNEW,G_MREC + M_NEW(a5)
	bsr write_result
	.word _ExitToShell

| the four points go to (a2)
read_mouse:
	move.l LM_MTEMP,(a2)
	move.l LM_RAWMOUSE,4(a2)
	move.l LM_MOUSE,8(a2)
	pea 12(a2)
	.word _GetMouse
	rts

| the cursor goes to d3
put_cursor:
	move.l d3,LM_MTEMP
	move.l d3,LM_RAWMOUSE
	move.l d3,LM_MOUSE
	move.b LM_CRSRCOUPLE,LM_CRSRNEW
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
	lea G_MREC(a5),a0
	move.l a0,G_PB + IO_BUFFER(a5)
	move.l #M_SIZE,G_PB + IO_REQCOUNT(a5)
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
	.ascii "SCRDEPTH1.result"
