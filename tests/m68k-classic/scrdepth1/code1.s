| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the screen depth fixture scrdepth1. After the usual start-up calls it reads the depth of the main device (GetMainDevice, its pixel
| map's pixelSize), the pixel map's base address and row size, qd.screenBits and the low-memory globals ScrnBase and ScreenRow, goes through its
| event loop and reads the depth again. The depth is the one the launcher chose for the program (its setting, or Automatic by its resources) and
| set before the program starts, so it is read once before InitGraf too; the record goes to the file "SCRDEPTH1.result".
	.include "scrdepth1.inc"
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

	| the screen has its depth before the program initializes QuickDraw
	clr.l -(sp)
	.word _GetMainDevice
	move.l (sp)+,d0
	beq 1f
	move.l d0,a0
	move.l (a0),a0
	move.l GD_PMAP(a0),a0
	move.l (a0),a0
	move.w PM_PIXELSIZE(a0),G_RECORD + R_DEPTH_EARLY(a5)
1:
	pea G_QD_THEPORT(a5)
	.word _InitGraf
	.word _InitFonts
	.word _InitWindows
	.word _InitMenus
	.word _TEInit
	clr.l -(sp)
	.word _InitDialogs
	move.w #1,G_RECORD + R_STAGE(a5)

	| the main device's pixel map
	clr.l -(sp)
	.word _GetMainDevice
	move.l (sp)+,a0
	move.l a0,d0
	beq 9f
	move.l (a0),a0
	move.l GD_PMAP(a0),a0
	move.l (a0),a0
	move.w PM_PIXELSIZE(a0),G_RECORD + R_DEPTH(a5)
	move.l PM_BASEADDR(a0),G_RECORD + R_PM_BASE(a5)
	move.w PM_ROWBYTES(a0),d0
	and.w #0x3FFF,d0
	move.w d0,G_RECORD + R_PM_ROWBYTES(a5)
	move.w #2,G_RECORD + R_STAGE(a5)

	| qd.screenBits and the low-memory globals
	move.w G_SB_ROWBYTES(a5),G_RECORD + R_SB_ROWBYTES(a5)
	move.l G_SB_BASE(a5),G_RECORD + R_SB_BASE(a5)
	move.w G_SB_BOUNDS + 6(a5),G_RECORD + R_SB_RIGHT(a5)
	move.w G_SB_BOUNDS + 4(a5),G_RECORD + R_SB_BOTTOM(a5)
	move.l LM_SCRNBASE,G_RECORD + R_SCRNBASE(a5)
	move.w LM_SCREENROW,G_RECORD + R_SCREENROW(a5)

	| the depth stays after the event loop
	PASSES 5
	clr.l -(sp)
	.word _GetMainDevice
	move.l (sp)+,a0
	move.l (a0),a0
	move.l GD_PMAP(a0),a0
	move.l (a0),a0
	move.w PM_PIXELSIZE(a0),G_RECORD + R_DEPTH_LATER(a5)
	move.w #3,G_RECORD + R_STAGE(a5)

9:	bsr write_result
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
result_name:	.byte 16
	.ascii "SCRDEPTH1.result"
