| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the window list fixture winlist1 (Inside Macintosh: Macintosh Toolbox Essentials, Window Manager, "The Window Record").
| WindowList in low memory and nextWindow of the window records name the windows from front to back, a window in the program's own
| storage by that storage. The record goes to WLST.r1.
	.include "winlist1.inc"
	.text
seg1_start:
	.word 0, 1

	| NewWindow(\storage, rect, title, FALSE, \proc, -1, FALSE, 0) into G_W(a5)
	.macro WINDOW storage, proc
	move.l #0x00500050,G_RECT(a5)
	move.l #0x00A00120,G_RECT + 4(a5)
	clr.l -(sp)
	\storage
	pea G_RECT(a5)
	pea title(pc)
	clr.b -(sp)
	move.w #\proc,-(sp)
	move.l #-1,-(sp)
	clr.b -(sp)
	clr.l -(sp)
	.word _NewWindow
	move.l (sp)+,G_W(a5)
	.endm

main:
	lea G_STORAGE(a5),a0
	move.w #BELOW_A5 / 4 - 2,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_R + R_MAGIC(a5)

	pea G_QD_THEPORT(a5)
	.word _InitGraf
	.word _InitFonts
	.word _InitWindows
	.word _InitMenus
	.word _TEInit
	clr.l -(sp)
	.word _InitDialogs

	move.w #1,G_R + R_STAGE(a5)
	lea G_STORAGE(a5),a0
	move.l a0,G_R + R_A(a5)
	WINDOW "pea G_STORAGE(a5)", PROC_DOC
	tst.l G_W(a5)
	beq done
	WINDOW "clr.l -(sp)", PROC_DOC
	move.l G_W(a5),G_R + R_B(a5)
	beq done
	move.w #2,G_R + R_STAGE(a5)
	move.l LM_WindowList,G_R + R_LIST1(a5)
	move.l G_R + R_B(a5),a0
	move.l NEXT_WINDOW(a0),G_R + R_NEXTB1(a5)
	move.l G_STORAGE + NEXT_WINDOW(a5),G_R + R_NEXTA1(a5)
	pea G_STORAGE(a5)
	.word _BringToFront
	move.w #3,G_R + R_STAGE(a5)
	move.l LM_WindowList,G_R + R_LIST2(a5)
	move.l G_STORAGE + NEXT_WINDOW(a5),G_R + R_NEXTA2(a5)
	move.l G_R + R_B(a5),a0
	move.l NEXT_WINDOW(a0),G_R + R_NEXTB2(a5)
	move.l G_R + R_B(a5),-(sp)
	.word _DisposeWindow
	move.w #4,G_R + R_STAGE(a5)
	move.l LM_WindowList,G_R + R_LIST3(a5)
	move.l G_STORAGE + NEXT_WINDOW(a5),G_R + R_NEXTA3(a5)
done:
	bsr write_file
	.word _ExitToShell

| Writes the record to WLST.r1
write_file:
	bsr clear_pb
	lea name_r1(pc),a1
	move.l a1,G_PB + IO_NAMEPTR(a5)
	lea G_PB(a5),a0
	.word _HCreate
	tst.w d0
	beq 10f
	cmp.w #DUP_FN_ERR,d0
	bne 20f
10:	bsr clear_pb
	lea name_r1(pc),a1
	move.l a1,G_PB + IO_NAMEPTR(a5)
	move.b #FS_WR_PERM,G_PB + IO_PERMSSN(a5)
	lea G_PB(a5),a0
	.word _HOpen
	tst.w d0
	bne 20f
	lea G_R(a5),a0
	move.l a0,G_PB + IO_BUFFER(a5)
	move.l #R_SIZE,G_PB + IO_REQCOUNT(a5)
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
title:	.byte 1
	.ascii "W"
	.even
name_r1:	.byte 7
	.ascii "WLST.r1"
