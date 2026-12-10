| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the window definition fixture wdef1 (Inside Macintosh volume I and Macintosh Toolbox Essentials, Window Manager, "Window
| Definition IDs" and "Defining Your Own Windows"). A window definition ID is 16 times the ID of the 'WDEF' resource of the definition
| function plus a variation code; the application's resource file has 'WDEF' 128 (wdef.s), and the System has rDocProc (16). Steps:
|   1. NewWindow(NIL, rect, title, TRUE, 128 * 16 + 5, -1, FALSE, 0): a window, whose definition got wNew once with the variation code 5
|      and the window NewWindow returned;
|   2. DisposeWindow of it: the definition gets wDispose;
|   3. NewWindow(storage, ..., 128 * 16 + 2): the window is the storage, and wNew got the storage;
|   4. GetNewWindow(128, NIL, -1), 'WIND' 128 with the definition ID 128 * 16 + 5: a window, and one more wNew;
|   5. NewWindow(NIL, ..., rDocProc): a window.
| The record goes to WDEF.r1.
	.include "wdef1.inc"
	.text
seg1_start:
	.word 0, 1

	| NewWindow(\storage, rect, title, TRUE, \proc, -1, FALSE, 0) into G_W(a5)
	.macro WINDOW storage, proc
	move.l #0x00500050,G_RECT(a5)
	move.l #0x00A00120,G_RECT + 4(a5)
	clr.l -(sp)
	\storage
	pea G_RECT(a5)
	pea title(pc)
	move.b #1,-(sp)
	move.w #\proc,-(sp)
	move.l #-1,-(sp)
	clr.b -(sp)
	clr.l -(sp)
	.word _NewWindow
	move.l (sp)+,G_W(a5)
	.endm

	| the count of the message \msg into the word \out(a5)
	.macro COUNT out, msg
	moveq #0,d0
	move.b SCRATCH + \msg,d0
	move.w d0,\out(a5)
	.endm

	| 1 into the word \out(a5) when d0 equals \to(a5)
	.macro SAME out, to
	cmp.l \to(a5),d0
	bne 1f
	move.w #1,\out(a5)
1:
	.endm

main:
	lea G_STORAGE(a5),a0
	move.w #BELOW_A5 / 4 - 2,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_R + R_MAGIC(a5)
	bsr clear_scratch

	pea G_QD_THEPORT(a5)
	.word _InitGraf
	.word _InitFonts
	.word _InitWindows
	.word _InitMenus
	.word _TEInit
	clr.l -(sp)
	.word _InitDialogs

	move.w #1,G_R + R_STAGE(a5)
	WINDOW "clr.l -(sp)", PROC_OWN
	tst.l G_W(a5)
	beq done
	move.w #1,G_R + R_NEW_OK(a5)
	COUNT G_R + R_NEW_COUNT, MSG_NEW
	moveq #0,d0
	move.b SCRATCH + S_VARCODE,d0
	move.w d0,G_R + R_VARCODE(a5)
	move.l SCRATCH + S_WINDOW,d0
	SAME G_R + R_NEW_PTR, G_W

	move.w #2,G_R + R_STAGE(a5)
	move.l G_W(a5),-(sp)
	.word _DisposeWindow
	COUNT G_R + R_DISPOSE_COUNT, MSG_DISPOSE

	move.w #3,G_R + R_STAGE(a5)
	bsr clear_scratch
	WINDOW "pea G_STORAGE(a5)", PROC_OWN_STORAGE
	lea G_STORAGE(a5),a0
	move.l a0,d0
	SAME G_R + R_STORAGE_OK, G_W
	move.l SCRATCH + S_WINDOW,d0
	SAME G_R + R_STORAGE_PTR, G_W

	move.w #4,G_R + R_STAGE(a5)
	bsr clear_scratch
	clr.l -(sp)
	move.w #128,-(sp)
	clr.l -(sp)
	move.l #-1,-(sp)
	.word _GetNewWindow
	move.l (sp)+,d0
	beq 2f
	move.w #1,G_R + R_GETNEW_OK(a5)
2:	COUNT G_R + R_GETNEW_COUNT, MSG_NEW

	move.w #5,G_R + R_STAGE(a5)
	WINDOW "clr.l -(sp)", RDOC_PROC
	tst.l G_W(a5)
	beq 3f
	move.w #1,G_R + R_RDOC_OK(a5)
3:	move.w #6,G_R + R_STAGE(a5)
done:
	bsr write_file
	.word _ExitToShell

clear_scratch:
	lea SCRATCH,a0
	clr.l (a0)+
	clr.l (a0)+
	clr.l (a0)+
	rts

| Writes the record to WDEF.r1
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
	.ascii "WDEF.r1"
