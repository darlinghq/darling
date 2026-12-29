| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the screen colour table fixture. The application has a 'clut' resource 8 of its own, all black (as a game keeps one to fade the screen
| out with). GetCTable(8) gives that table, the first 'clut' 8 of the resource chain; the main screen's colour table is the system's standard one of
| its depth, which a program changes with SetEntries or the Palette Manager, not by having a 'clut' resource (Inside Macintosh: Imaging With
| QuickDraw, "Color QuickDraw": the screen's color table belongs to its graphics device). The program reads the main device's table through
| gdPMap and pmTable, and GetCTable(8), and writes what it found to "SCLUT1.result".
	.include "screenclut1.inc"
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

	| the main screen's table: GetMainDevice, gdPMap, pmTable
	clr.l -(sp)
	.word _GetMainDevice
	move.l (sp)+,d0
	beq 9f
	bsr deref
	move.l GD_PMAP(a0),d0
	bsr deref
	move.w PM_PIXELSIZE(a0),G_RECORD + R_DEPTH(a5)
	move.l PM_TABLE(a0),d0
	beq 9f
	bsr deref
	move.w CT_SIZE(a0),G_RECORD + R_SIZE(a5)
	move.l CT_TABLE + 2(a0),G_RECORD + R_ENTRY0(a5)
	move.w CT_TABLE + 6(a0),G_RECORD + R_ENTRY0 + 4(a5)
	bsr count_nonblack
	move.w d0,G_RECORD + R_NONBLACK(a5)
9:	| GetCTable(8): the program's own 'clut' 8
	clr.l -(sp)
	move.w #8,-(sp)
	.word _GetCTable
	move.l (sp)+,d0
	beq 10f
	bsr deref
	move.w CT_SIZE(a0),G_RECORD + R_APP_SIZE(a5)
	bsr count_nonblack
	move.w d0,G_RECORD + R_APP_NONBLACK(a5)
10:	bsr write_result
	.word _ExitToShell

| a0 = *(handle in d0), the address made clean (24-bit addressing keeps flags in the high byte of a master pointer)
deref:
	.word _StripAddress
	move.l d0,a0
	move.l (a0),d0
	.word _StripAddress
	move.l d0,a0
	rts

| d0 = the number of entries of the table at a0 whose colour is not black
count_nonblack:
	moveq #0,d0
	move.w CT_SIZE(a0),d1
	lea CT_TABLE(a0),a1
1:	move.w 2(a1),d2
	or.w 4(a1),d2
	or.w 6(a1),d2
	beq 2f
	addq.w #1,d0
2:	addq.l #8,a1
	dbra d1,1b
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
result_name:	.byte 13
	.ascii "SCLUT1.result"
