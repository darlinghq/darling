| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the centry1 fixture: main. Reserves and protects an entry of an 8-bit device's table. Writes the 32-byte result record to the file "CENTRY1.result" in the default
| directory, then _ExitToShell.
	.include "centry1.inc"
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
	pea G_RECT(a5)
	clr.w -(sp)
	clr.w -(sp)
	move.w #16,-(sp)
	move.w #16,-(sp)
	.word _SetRect
	subq.l #2,sp
	pea G_GW(a5)
	move.w #8,-(sp)
	pea G_RECT(a5)
	clr.l -(sp)
	clr.l -(sp)
	clr.l -(sp)
	move.l #SEL_NEWGWORLD,d0
	.word _QDExtensions
	move.w (sp)+,G_RECORD + R_ERR(a5)
	bne 9f
	move.l G_GW(a5),-(sp)
	clr.l -(sp)
	move.l #SEL_SETGWORLD,d0
	.word _QDExtensions
	| the colour of entry ENTRY
	move.l #ENTRY,-(sp)
	pea G_RGB(a5)
	.word _Index2Color
	clr.l -(sp)
	pea G_RGB(a5)
	.word _Color2Index
	move.l (sp)+,d0
	move.w d0,G_RECORD + R_BASE(a5)
	| reserved
	move.w #ENTRY,-(sp)
	move.w #0x0100,-(sp)
	.word _ReserveEntry
	clr.l -(sp)
	pea G_RGB(a5)
	.word _Color2Index
	move.l (sp)+,G_RECORD + R_RESERVED(a5)
	move.w #ENTRY,-(sp)
	clr.w -(sp)
	.word _ReserveEntry
	clr.l -(sp)
	pea G_RGB(a5)
	.word _Color2Index
	move.l (sp)+,G_RECORD + R_UNRESERVED(a5)
	| protected: SetEntries(ENTRY, 0, {value 0, rgb 1,2,3}) must not change it
	move.w #0,G_SPEC(a5)
	move.w #1,G_SPEC + 2(a5)
	move.w #2,G_SPEC + 4(a5)
	move.w #3,G_SPEC + 6(a5)
	move.w #ENTRY,-(sp)
	move.w #0x0100,-(sp)
	.word _ProtectEntry
	move.w #ENTRY,-(sp)
	clr.w -(sp)
	pea G_SPEC(a5)
	.word _SetEntries
	move.l #ENTRY,-(sp)
	pea G_RGB2(a5)
	.word _Index2Color
	move.l G_RGB(a5),d0
	cmp.l G_RGB2(a5),d0
	bne 1f
	move.w G_RGB + 4(a5),d0
	cmp.w G_RGB2 + 4(a5),d0
	beq 2f
1:	move.w #1,G_RECORD + R_PROT_CHANGED(a5)
2:	move.w #ENTRY,-(sp)
	clr.w -(sp)
	.word _ProtectEntry
	move.w #ENTRY,-(sp)
	clr.w -(sp)
	pea G_SPEC(a5)
	.word _SetEntries
	move.l #ENTRY,-(sp)
	pea G_RGB2(a5)
	.word _Index2Color
	cmp.w #1,G_RGB2(a5)
	bne 3f
	move.w #1,G_RECORD + R_UNPROT_CHANGED(a5)
3:	clr.l -(sp)			| RestoreDeviceClut(NIL): the main screen's table
	move.l #SEL_RESTOREDEVICECLUT,d0
	.word _PaletteDispatch
	move.w #1,G_RECORD + R_RESTORED(a5)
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

result_name:	.byte 14
	.ascii "CENTRY1.result"
