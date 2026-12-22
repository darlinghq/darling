| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the window record fixture winrec1 (Inside Macintosh: Macintosh Toolbox Essentials, Window Manager, "The Window Record",
| "Window Definition IDs" and "Defining Your Own Windows"). windowDefProc of a window record is the handle of the window definition
| function, the 'WDEF' resource whose ID is the definition ID divided by 16. Steps:
|   1. NewWindow(storage, ..., noGrowDocProc): windowDefProc is GetResource('WDEF', 0).
|   2. The definition of that handle is called with wHit, as an application does for a message it leaves to the standard definition.
|   3. GetWVariant of the window gives the variation code 4.
|   4. The application stores a value of its own in windowDefProc; it is still there after SetWRefCon.
|   5. GetNewWindow(128, NIL, -1) ('WIND' 128, definition ID 8): windowDefProc is set too.
|   6. NewWindow(NIL, ..., rDocProc): windowDefProc is GetResource('WDEF', 1).
| The record goes to WREC.r1.
	.include "winrec1.inc"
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

	| GetResource('WDEF', \id) into the long \out(a5)
	.macro DEFINITION id, out
	clr.l -(sp)
	move.l #0x57444546,-(sp)
	move.w #\id,-(sp)
	.word _GetResource
	move.l (sp)+,\out(a5)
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
	WINDOW "pea G_STORAGE(a5)", PROC_DOC
	tst.l G_W(a5)
	beq done
	move.l G_STORAGE + DEF_PROC(a5),G_R + R_FIELD(a5)
	DEFINITION 0, G_R + R_WDEF0

	move.w #2,G_R + R_STAGE(a5)
	move.l G_R + R_FIELD(a5),d0
	beq 2f
	move.l d0,-(sp)
	.word _LoadResource
	move.l G_R + R_FIELD(a5),a0
	.word _HLock
	move.l sp,G_SP(a5)
	clr.l -(sp)			| the result
	move.w #PROC_DOC,-(sp)		| varCode
	pea G_STORAGE(a5)		| theWindow
	move.w #1,-(sp)			| wHit
	clr.l -(sp)			| param
	move.l G_R + R_FIELD(a5),a0
	move.l (a0),a0
	jsr (a0)
	move.l (sp)+,G_R + R_HIT(a5)
	cmp.l G_SP(a5),sp
	bne 2f
	move.w #1,G_R + R_STACK_OK(a5)

2:	move.l sp,G_SP(a5)
	clr.w -(sp)
	move.l G_W(a5),-(sp)
	.word _GetWVariant
	move.w (sp)+,G_R + R_VARIANT(a5)
	cmp.l G_SP(a5),sp
	bne 5f
	move.w #1,G_R + R_VARIANT_STACK(a5)
5:	move.w #3,G_R + R_STAGE(a5)
	move.l #STORED,G_STORAGE + DEF_PROC(a5)
	move.l G_W(a5),-(sp)
	move.l #REFCON,-(sp)
	.word _SetWRefCon
	move.l G_STORAGE + DEF_PROC(a5),G_R + R_STORED(a5)
	clr.l -(sp)
	move.l G_W(a5),-(sp)
	.word _GetWRefCon
	move.l (sp)+,G_R + R_REFCON(a5)

	move.w #4,G_R + R_STAGE(a5)
	clr.l -(sp)
	move.w #128,-(sp)
	clr.l -(sp)
	move.l #-1,-(sp)
	.word _GetNewWindow
	move.l (sp)+,d0
	beq 3f
	move.l d0,a0
	move.l DEF_PROC(a0),G_R + R_TEMPLATE(a5)

3:	move.w #5,G_R + R_STAGE(a5)
	WINDOW "clr.l -(sp)", PROC_ROUNDED
	move.l G_W(a5),d0
	beq 4f
	move.l d0,a0
	move.l DEF_PROC(a0),G_R + R_ROUNDED(a5)
4:	DEFINITION 1, G_R + R_WDEF1
	move.w #6,G_R + R_STAGE(a5)
done:
	bsr write_file
	.word _ExitToShell

| Writes the record to WREC.r1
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
	.ascii "WREC.r1"
