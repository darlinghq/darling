| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the cpal1 fixture: main. Makes a palette, sets and gets an entry's colour and usage, disposes of it. Writes the 32-byte result record to the file "CPAL1.result" in the default
| directory, then _ExitToShell.
	.include "cpal1.inc"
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
	move.w #4,-(sp)			| four entries
	clr.l -(sp)			| no colour table to take them from
	clr.w -(sp)			| pmCourteous
	clr.w -(sp)			| tolerance 0
	.word _NewPalette
	move.l (sp)+,d3
	beq 9f
	clr.l -(sp)
	move.w #4,-(sp)			| four entries
	clr.l -(sp)			| no colour table to take them from
	clr.w -(sp)			| pmCourteous
	clr.w -(sp)			| tolerance 0
	.word _NewPalette
	move.l (sp)+,d4
	beq 9f
	move.w #0x1234,G_RGB(a5)
	move.w #0x5678,G_RGB + 2(a5)
	move.w #0x9ABC,G_RGB + 4(a5)
	move.l d3,-(sp)
	move.w #1,-(sp)
	pea G_RGB(a5)
	.word _SetEntryColor
	move.w #0x1111,G_RGB(a5)
	move.w #0x2222,G_RGB + 2(a5)
	move.w #0x3333,G_RGB + 4(a5)
	move.l d3,-(sp)
	move.w #2,-(sp)
	pea G_RGB(a5)
	.word _SetEntryColor
	move.w #0x2222,G_RGB(a5)
	move.w #0x2222,G_RGB + 2(a5)
	move.w #0x2222,G_RGB + 4(a5)
	move.l d3,-(sp)
	move.w #0,-(sp)
	pea G_RGB(a5)
	.word _SetEntryColor
	move.l d3,-(sp)
	move.w #1,-(sp)
	move.w #4,-(sp)			| pmAnimated
	move.w #0x00FF,-(sp)
	.word _SetEntryUsage
	| CopyPalette(src, dst, srcEntry 1, dstEntry 2, dstLength 2)
	move.l d3,-(sp)
	move.l d4,-(sp)
	move.w #1,-(sp)
	move.w #2,-(sp)
	move.w #2,-(sp)
	.word _CopyPalette
	move.l d4,-(sp)
	move.w #2,-(sp)
	pea G_RGB2(a5)
	.word _GetEntryColor
	move.w G_RGB2(a5),G_RECORD + R_RED(a5)
	move.w G_RGB2 + 2(a5),G_RECORD + R_GREEN(a5)
	move.w G_RGB2 + 4(a5),G_RECORD + R_BLUE(a5)
	move.l d4,-(sp)
	move.w #2,-(sp)
	pea G_USAGE(a5)
	pea G_TOL(a5)
	.word _GetEntryUsage
	move.w G_USAGE(a5),G_RECORD + R_USAGE(a5)
	move.w G_TOL(a5),G_RECORD + R_TOL(a5)
	move.l d4,-(sp)
	move.w #3,-(sp)
	pea G_RGB2(a5)
	.word _GetEntryColor
	move.w G_RGB2(a5),G_RECORD + R_RED3(a5)
	| CopyPalette(src, dst, 0, 3, 10): the destination has room for one entry
	move.l d3,-(sp)
	move.l d4,-(sp)
	clr.w -(sp)
	move.w #3,-(sp)
	move.w #10,-(sp)
	.word _CopyPalette
	move.l d4,-(sp)
	move.w #3,-(sp)
	pea G_RGB2(a5)
	.word _GetEntryColor
	move.w G_RGB2(a5),G_RECORD + R_CLAMP(a5)
	move.l d4,-(sp)
	clr.w -(sp)
	pea G_RGB2(a5)
	.word _GetEntryColor
	move.w G_RGB2(a5),G_RECORD + R_UNTOUCHED(a5)
	move.w #1,G_RECORD + R_DONE(a5)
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

result_name:	.byte 12
	.ascii "CPAL1.result"
