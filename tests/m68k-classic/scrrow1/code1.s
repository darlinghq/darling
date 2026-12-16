| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the screen row fixture scrrow1. A program of the time before Color QuickDraw finds the screen through the low-memory globals ScrnBase
| and ScreenRow. After the program sets the main device to 4 bits and then to 8 bits (SetDepth, selector 0x0A13 of PaletteDispatch) the globals must
| still describe the main screen: the base address and the row size of the device's pixel map. The results go to the file "SCRROW1.result".
	.include "scrrow1.inc"
	.text
seg1_start:
	.word 0, 1

	.macro SETDEPTH depth
	subq.w #2,sp
	move.l G_GD(a5),-(sp)
	move.w #\depth,-(sp)
	move.w #1,-(sp)
	move.w #1,-(sp)
	move.l #SEL_SETDEPTH,d0
	.word _PaletteDispatch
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

	subq.w #4,sp
	.word _GetMainDevice
	move.l (sp)+,G_GD(a5)

	move.w #1,G_RECORD + R_STAGE(a5)
	SETDEPTH 4
	move.w (sp)+,d0
	lea G_RECORD + R_PHASE4(a5),a2
	bsr phase

	move.w #2,G_RECORD + R_STAGE(a5)
	SETDEPTH 8
	move.w (sp)+,d0
	lea G_RECORD + R_PHASE8(a5),a2
	bsr phase

	move.w #3,G_RECORD + R_STAGE(a5)
	bsr write_result
	.word _ExitToShell

| phase: d0 = SetDepth's result, a2 = the phase's record: the result, ScreenRow, ScrnBase and the main device's pixel map's rowBytes and baseAddr
phase:
	move.w d0,R_ERR(a2)
	move.w LM_ScreenRow,R_ROW(a2)
	move.l LM_ScrnBase,R_BASE(a2)
	move.l G_GD(a5),a0
	move.l (a0),a0
	move.l 22(a0),a0		| gdPMap, a handle
	move.l (a0),a0			| the pixel map
	move.w 4(a0),d0
	and.w #0x3FFF,d0
	move.w d0,R_PMROW(a2)
	move.l (a0),R_PMBASE(a2)
	rts

write_result:
	bsr clear_pb
	lea result_name(pc),a0
	move.l a0,G_PB + IO_NAMEPTR(a5)
	lea G_PB(a5),a0
	.word _HCreate
	tst.w d0
	beq 10f
	cmp.w #DUP_FN_ERR,d0
	bne 20f
10:	bsr clear_pb
	lea result_name(pc),a0
	move.l a0,G_PB + IO_NAMEPTR(a5)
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

	.even
result_name:	.byte 14
	.ascii "SCRROW1.result"
