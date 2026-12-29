| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the fixture depthkeep1: a program that wants a screen of 8 bits. It reads the depth of the main device after InitGraf, switches it to
| 8 bits with SetDepth when it is another (Imaging With QuickDraw, "Graphics Devices"), reads it again, puts the depth it found back with
| SetDepth before it quits, as programs do, and reads it a third time. The record goes to the file "SCRDEPTH1.result". Uses the constants of
| scrdepth1.
	.include "scrdepth1.inc"
	.set _PaletteDispatch, 0xAAA2
	.set SEL_SETDEPTH, 0x0A13	| SetDepth's selector: 10 bytes of parameters, routine 0x13
	.set WANTED_DEPTH, 8
	.set K_MAGIC, 0			| 'DKP1'
	.set K_FOUND, 4			| word: the depth after InitGraf
	.set K_SWITCHED, 6		| word: the depth after the program switched it
	.set K_RESTORED, 8		| word: the depth after it put the first one back
	.set K_CALLS, 10		| word: how many times it called SetDepth
	.set K_ERRORS, 12		| word: the OSErrs of the calls, or-ed
	.set K_RIGHT, 14		| word: qd.screenBits.bounds.right after InitGraf
	.set K_SIZE, 16
	.set K_RECORD_MAGIC, 0x444B5031

	.text
seg1_start:
	.word 0, 1

main:
	lea G_RECORD(a5),a0
	moveq #K_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #K_RECORD_MAGIC,G_RECORD + K_MAGIC(a5)

	pea G_QD_THEPORT(a5)
	.word _InitGraf
	.word _InitFonts
	.word _InitWindows
	.word _InitMenus
	.word _TEInit
	clr.l -(sp)
	.word _InitDialogs
	move.w G_SB_BOUNDS + 6(a5),G_RECORD + K_RIGHT(a5)

	bsr main_depth
	move.w d0,G_RECORD + K_FOUND(a5)
	cmp.w #WANTED_DEPTH,d0
	beq 2f
	move.w #WANTED_DEPTH,d3
	bsr set_depth
2:	bsr main_depth
	move.w d0,G_RECORD + K_SWITCHED(a5)
	cmp.w G_RECORD + K_FOUND(a5),d0
	beq 3f
	move.w G_RECORD + K_FOUND(a5),d3
	bsr set_depth
3:	bsr main_depth
	move.w d0,G_RECORD + K_RESTORED(a5)
	bsr write_result
	.word _ExitToShell

| d0: the depth of the main device
main_depth:
	clr.l -(sp)
	.word _GetMainDevice
	move.l (sp)+,a0
	move.l (a0),a0
	move.l GD_PMAP(a0),a0
	move.l (a0),a0
	move.w PM_PIXELSIZE(a0),d0
	rts

| SetDepth(GetMainDevice(), d3, 1, 1): FUNCTION SetDepth (aDevice: GDHandle; depth, whichFlags, flags: Integer): OSErr
set_depth:
	addq.w #1,G_RECORD + K_CALLS(a5)
	clr.w -(sp)
	clr.l -(sp)
	.word _GetMainDevice
	move.w d3,-(sp)
	move.w #1,-(sp)
	move.w #1,-(sp)
	move.w #SEL_SETDEPTH,d0
	.word _PaletteDispatch
	move.w (sp)+,d0
	or.w d0,G_RECORD + K_ERRORS(a5)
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
	move.l #K_SIZE,G_PB + IO_REQCOUNT(a5)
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
