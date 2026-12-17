| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the getauxwin1 fixture: GetAuxWin on a color window that has no color table of its own gives FALSE and the default auxiliary window
| record (Inside Macintosh: Imaging With QuickDraw, Color Window Manager), the same handle each time, whose awCTable is a color table of five entries. Writes the result record to the file "GETAUXWIN1.result" and calls _ExitToShell.
	.include "getauxwin1.inc"
	.text
seg1_start:
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)

	lea G_RECT(a5),a0			| 40,40 to 140,240
	move.w #40,(a0)+
	move.w #40,(a0)+
	move.w #140,(a0)+
	move.w #240,(a0)

	clr.l -(sp)				| the WindowPtr
	clr.l -(sp)				| wStorage: NIL
	pea G_RECT(a5)
	pea title(pc)
	clr.w -(sp)				| visible: false
	clr.w -(sp)				| procID: documentProc
	move.l #-1,-(sp)			| behind: in front
	clr.w -(sp)				| goAwayFlag: false
	move.l #0x12345678,-(sp)		| refCon
	.word _NewCWindow
	move.l (sp)+,a3
	move.l a3,G_RECORD + R_WINDOW(a5)
	move.l a3,d0
	beq 2f
	clr.w -(sp)				| GetAuxWin(window, awHndl)
	move.l a3,-(sp)
	pea G_AW(a5)
	.word _GetAuxWin
	move.w (sp)+,G_RECORD + R_RESULT(a5)
	move.l G_AW(a5),a2
	move.l a2,G_RECORD + R_HANDLE(a5)
	move.l a2,d0
	beq 1f
	move.l (a2),a0
	move.l 0(a0),G_RECORD + R_NEXT(a5)
	move.l 4(a0),G_RECORD + R_OWNER(a5)
	move.l 8(a0),a1
	move.l a1,G_RECORD + R_CTAB(a5)
	move.l a1,d0
	beq 1f
	move.l (a1),a1
	lea G_RECORD + R_TABLE(a5),a0
	moveq #48 / 4 - 1,d0
3:	move.l (a1)+,(a0)+
	dbra d0,3b
1:	clr.w -(sp)				| the second call
	move.l a3,-(sp)
	pea G_AW(a5)
	.word _GetAuxWin
	move.w (sp)+,G_RECORD + R_RESULT2(a5)
	move.l G_AW(a5),G_RECORD + R_HANDLE2(a5)
	move.l a3,-(sp)
	.word _DisposeWindow
2:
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
result_name:	.byte 17
	.ascii "GETAUXWIN1.result"

title:	.byte 1
	.ascii "T"
	.even
