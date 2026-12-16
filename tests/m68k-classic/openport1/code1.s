| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the new-port fixture openport1, an application of Mac OS before Color QuickDraw that has the screen to itself (a SIZE resource without
| acceptSuspendResumeEvents). A port that OpenPort or OpenCPort makes draws into the screen: its portBits (portPixMap) are the screen's and its portRect is
| the screen's rectangle (Inside Macintosh: Imaging With QuickDraw, "OpenPort" and "OpenCPort"). The program opens a GrafPort and paints a black rectangle
| with it, then opens a CGrafPort and paints another; the host photographs the screen (the file OPENPORT1.p1 says when, OPENPORT1.g1 lets the program
| go on) and check_shots.py looks for the two rectangles. The record of the two ports' fields and of qd.screenBits goes to the file "OPENPORT1.result".
	.include "openport1.inc"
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

	move.l G_SB_BASE(a5),G_RECORD + R_SB_BASE(a5)
	move.w G_SB_ROWBYTES(a5),G_RECORD + R_SB_ROWBYTES(a5)
	move.l G_SB_BOUNDS(a5),G_RECORD + R_SB_BOUNDS(a5)
	move.l G_SB_BOUNDS + 4(a5),G_RECORD + R_SB_BOUNDS + 4(a5)

	| a GrafPort: its portBits and portRect, and a black rectangle painted with it
	move.w #1,G_RECORD + R_STAGE(a5)
	pea G_PORT(a5)
	.word _OpenPort
	lea G_PORT(a5),a0
	move.l 2(a0),G_RECORD + R_GP_BASE(a5)
	move.w 6(a0),G_RECORD + R_GP_ROWBYTES(a5)
	move.l 8(a0),G_RECORD + R_GP_BOUNDS(a5)
	move.l 12(a0),G_RECORD + R_GP_BOUNDS + 4(a5)
	move.l 16(a0),G_RECORD + R_GP_RECT(a5)
	move.l 20(a0),G_RECORD + R_GP_RECT + 4(a5)
	pea rect_a(pc)
	.word _PaintRect

	| a CGrafPort: its pixel map and portRect, and a second rectangle
	move.w #2,G_RECORD + R_STAGE(a5)
	pea G_CPORT(a5)
	.word _OpenCPort
	lea G_CPORT(a5),a0
	move.w 6(a0),G_RECORD + R_CP_VERSION(a5)
	move.l 16(a0),G_RECORD + R_CP_RECT(a5)
	move.l 20(a0),G_RECORD + R_CP_RECT + 4(a5)
	move.l 2(a0),a1			| the handle of the pixel map
	move.l (a1),a1
	move.l (a1),G_RECORD + R_CP_BASE(a5)
	move.w 4(a1),G_RECORD + R_CP_ROWBYTES(a5)
	move.l 6(a1),G_RECORD + R_CP_BOUNDS(a5)
	move.l 10(a1),G_RECORD + R_CP_BOUNDS + 4(a5)
	pea rect_b(pc)
	.word _PaintRect

	| the host photographs the screen
	move.w #3,G_RECORD + R_STAGE(a5)
	PASSES 3
	bsr clear_pb
	lea name_p1(pc),a0
	move.l a0,G_PB + IO_NAMEPTR(a5)
	lea G_PB(a5),a0
	.word _HCreate
wait:	PASSES 1
	bsr clear_pb
	lea name_g1(pc),a0
	move.l a0,G_PB + IO_NAMEPTR(a5)
	lea G_PB(a5),a0
	.word _HOpen
	tst.w d0
	bne wait
	move.w G_PB + IO_REFNUM(a5),d1
	bsr clear_pb
	move.w d1,G_PB + IO_REFNUM(a5)
	lea G_PB(a5),a0
	.word _Close

	move.w #4,G_RECORD + R_STAGE(a5)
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
rect_a:		.word 100, 40, 140, 100		| top, left, bottom, right: 60 by 40 pixels
rect_b:		.word 100, 140, 140, 200
name_p1:	.byte 12
	.ascii "OPENPORT1.p1"
	.even
name_g1:	.byte 12
	.ascii "OPENPORT1.g1"
	.even
result_name:	.byte 16
	.ascii "OPENPORT1.result"
