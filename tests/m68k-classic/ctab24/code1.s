| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the color table handle fixture ctab24. GetCTable gives a new handle to a color table (Inside Macintosh: Imaging With QuickDraw,
| "GetCTable"), a handle of the Memory Manager that the program may use as any other: GetHandleSize, HGetState, HLock and HUnlock, SetHandleSize,
| and DisposeCTable to dispose of it. A program of 24-bit addressing (the SIZE resource without is32BitCompatible, build.sh's default) can only
| reach the first 16 MiB, and its handles keep the Memory Manager's flags in the high byte of the master pointer (Inside Macintosh: Memory,
| "Addressing Modes"), so the program strips the master pointer (StripAddress) before it reads the table. It does this for the table of its own
| 'clut' resource 130 and for the standard table 8, and writes what it found to "CTAB24.result".
	.include "ctab24.inc"
	.text
seg1_start:
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 2 - 1,d0
1:	clr.w (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)

	pea G_QD_THEPORT(a5)
	.word _InitGraf
	.word _InitFonts
	.word _InitWindows

	move.w #1,G_RECORD + R_STAGE(a5)
	lea G_RECORD + T1(a5),a3
	move.w #130,d3
	bsr table
	move.w #2,G_RECORD + R_STAGE(a5)
	lea G_RECORD + T2(a5),a3
	move.w #8,d3
	bsr table
	move.w #3,G_RECORD + R_STAGE(a5)
	bsr write_result
	.word _ExitToShell

| table: GetCTable(d3), what the Memory Manager says of the handle, into the record part at a3
table:
	clr.l -(sp)
	move.w d3,-(sp)
	.word _GetCTable
	move.l (sp)+,d4
	move.l d4,T_HANDLE(a3)
	beq 9f
	move.l d4,a0
	move.l (a0),T_MASTER(a3)
	move.l d4,a0
	.word _GetHandleSize
	move.l d0,T_SIZE(a3)
	move.w MEM_ERR,T_SIZE_ERR(a3)
	move.l d4,a0
	.word _HGetState
	ext.w d0
	move.w d0,T_STATE(a3)
	move.l d4,a0
	.word _HLock
	move.l d4,a0
	.word _HGetState
	ext.w d0
	move.w d0,T_LOCKED(a3)
	| the table through the stripped master pointer
	move.l d4,a0
	move.l (a0),d0
	.word _StripAddress
	move.l d0,a0
	move.w CT_SIZE(a0),T_CTSIZE(a3)
	move.w CT_TABLE + 8 + 2(a0),T_RED1(a3)
	move.l d4,a0
	.word _HUnlock
	move.l d4,a0
	.word _GetHandleSize
	add.l #16,d0
	move.l d4,a0
	.word _SetHandleSize
	move.w MEM_ERR,T_GROW_ERR(a3)
	move.l d4,a0
	.word _GetHandleSize
	move.l d0,T_GROWN(a3)
	move.l d4,-(sp)
	.word _DisposeCTable
	move.w MEM_ERR,T_DISPOSE_ERR(a3)
9:	rts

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
	.ascii "CTAB24.result"
