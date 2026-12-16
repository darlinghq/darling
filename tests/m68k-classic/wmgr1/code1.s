| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the Window Manager port fixture wmgr1 (Macintosh Toolbox Essentials, Window Manager, "Low-Level Routines": GetWMgrPort,
| ClipAbove, SaveOld, DrawNew). Two document windows: A, content (60, 40, 200, 300), and B in front of it, content (100, 100, 250, 400),
| which covers the bottom right of A. Then:
|   GetWMgrPort: a port that occupies all of the main screen (portRect = screenBits.bounds), the one the low-memory global WMgrPort names,
|     whose visible region is the desktop (GrayRgn);
|   ClipAbove(B): the clipRgn of the Window Manager port is the desktop (B is the front window): the global points (230, 350) of B and
|     (330, 480) of the desktop are in it;
|   ClipAbove(A): less B, which is in front of A: (230, 350) is not in it, (70, 50) of A and (330, 480) are;
|   SaveOld(A), SizeWindow(A, 300, 160, FALSE), DrawNew(A, TRUE): A gets an update event;
|   SaveOld(B), DrawNew(B, FALSE): comes back.
| The record goes to WMGR.r1.
	.include "wmgr1.inc"
	.text
seg1_start:
	.word 0, 1

	| NewWindow(NIL, rect, title, TRUE, documentProc, -1, FALSE, 0) into the long at \out(a5)
	.macro WINDOW out, tl, br
	move.l #\tl,G_RECT(a5)
	move.l #\br,G_RECT + 4(a5)
	clr.l -(sp)
	clr.l -(sp)
	pea G_RECT(a5)
	pea title(pc)
	move.b #1,-(sp)
	move.w #DOCUMENT_PROC,-(sp)
	move.l #-1,-(sp)
	clr.b -(sp)
	clr.l -(sp)
	.word _NewWindow
	move.l (sp)+,\out(a5)
	.endm

	| PtInRgn(pt, the clipRgn of the Window Manager port) into the word at \out(a5)
	.macro CLIPPT out, pt
	clr.w -(sp)
	move.l #\pt,-(sp)
	move.l G_PORT(a5),a0
	move.l GP_CLIPRGN(a0),-(sp)
	.word _PtInRgn
	move.b (sp)+,d0
	and.w #1,d0
	move.w d0,\out(a5)
	.endm

main:
	lea G_RECT(a5),a0
	move.w #(G_R + R_SIZE - G_RECT) / 4 - 1,d0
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
	WINDOW G_A, 0x003C0028, 0x00C8012C
	WINDOW G_B, 0x00640064, 0x00FA0190
	tst.l G_A(a5)
	beq done
	tst.l G_B(a5)
	beq done
	bsr drain

	move.w #2,G_R + R_STAGE(a5)
	pea G_PORT(a5)
	.word _GetWMgrPort
	move.l G_PORT(a5),d0
	beq done
	move.w #1,G_R + R_PORT(a5)
	cmp.l LM_WMGRPORT,d0
	bne 2f
	move.w #1,G_R + R_LOWMEM(a5)
2:	move.l d0,a0
	move.l GP_PORTRECT(a0),d1
	cmp.l G_QD_SCREEN_BOUNDS(a5),d1
	bne 3f
	move.l GP_PORTRECT + 4(a0),d1
	cmp.l G_QD_SCREEN_BOUNDS + 4(a5),d1
	bne 3f
	move.w #1,G_R + R_RECT(a5)
3:	clr.w -(sp)
	move.l GP_VISRGN(a0),-(sp)
	move.l LM_GRAYRGN,-(sp)
	.word _EqualRgn
	move.b (sp)+,d0
	and.w #1,d0
	move.w d0,G_R + R_VIS(a5)

	move.w #3,G_R + R_STAGE(a5)
	move.l G_B(a5),-(sp)
	.word _ClipAbove
	CLIPPT G_R + R_B_IN_B, 0x00E6015E
	CLIPPT G_R + R_B_DESK, 0x014A01E0

	move.w #4,G_R + R_STAGE(a5)
	move.l G_A(a5),-(sp)
	.word _ClipAbove
	CLIPPT G_R + R_A_IN_B, 0x00E6015E
	CLIPPT G_R + R_A_IN_A, 0x00460032
	CLIPPT G_R + R_A_DESK, 0x014A01E0

	move.w #5,G_R + R_STAGE(a5)
	move.l G_A(a5),-(sp)
	.word _SaveOld
	move.l G_A(a5),-(sp)
	move.w #300,-(sp)
	move.w #160,-(sp)
	clr.b -(sp)
	.word _SizeWindow
	bsr drain
	move.l G_A(a5),-(sp)
	move.b #1,-(sp)
	.word _DrawNew
	bsr drain
	move.w d3,G_R + R_DRAWNEW_A(a5)

	move.w #6,G_R + R_STAGE(a5)
	move.l G_B(a5),-(sp)
	.word _SaveOld
	move.l G_B(a5),-(sp)
	clr.b -(sp)
	.word _DrawNew
	move.w #1,G_R + R_DRAWNEW_DONE(a5)
	move.w #7,G_R + R_STAGE(a5)
done:
	bsr write_file
	.word _ExitToShell

| Takes the update events for 60 calls of GetNextEvent, each one answered with BeginUpdate and EndUpdate: d3 counts A's
drain:
	moveq #0,d3
	move.w #60,d6
1:	clr.w -(sp)
	move.w #UPDATE_MASK,-(sp)
	pea G_EVENT(a5)
	.word _GetNextEvent
	move.b (sp)+,d0
	beq 2f
	cmp.w #UPDATE_EVT,G_EVENT(a5)
	bne 2f
	move.l G_EVENT + 2(a5),d5
	cmp.l G_A(a5),d5
	bne 4f
	addq.w #1,d3
4:	move.l d5,-(sp)
	.word _BeginUpdate
	move.l d5,-(sp)
	.word _EndUpdate
2:	subq.w #1,d6
	bne 1b
	rts

| Writes the record to WMGR.r1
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
	.ascii "WMGR.r1"
