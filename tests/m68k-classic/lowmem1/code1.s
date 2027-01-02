| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the low-memory fixture: starts QuickDraw, reads the low-memory globals and compatibility initial values (the double
| click and caret times, the global timing variables, the screen's resolution and row size, the mouse scaling, PaintWhite, MonkeyLives and SoundGlue), the Finder information that AppParmHandle
| names and the QuickDraw globals at the application's A5, and writes them to the file "LMG1.result".
	.include "lowmem1.inc"
	.text
seg1_start:
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)

	| the globals as the application finds them, before any Toolbox call
	move.l LM_DoubleTime,G_RECORD + R_DOUBLETIME(a5)
	move.l LM_CaretTime,G_RECORD + R_CARETTIME(a5)
	move.w LM_MonkeyLives,G_RECORD + R_MONKEY(a5)
	move.w LM_PaintWhite,G_RECORD + R_PAINTWHITE(a5)
	move.l LM_MouseMask,G_RECORD + R_MASK(a5)
	move.l LM_MouseOffset,G_RECORD + R_OFFSET(a5)
	move.l LM_Lo3Bytes,G_RECORD + R_LO3(a5)
	move.l LM_SoundGlue,G_RECORD + R_SOUNDGLUE(a5)
	move.l LM_MinusOne,G_RECORD + R_MINUSONE(a5)
	move.w LM_TimeDBRA,G_RECORD + R_TIMEDBRA(a5)
	move.w LM_TimeSCCDB,G_RECORD + R_TIMESCCDB(a5)
	move.w LM_TimeSCSIDB,G_RECORD + R_TIMESCSIDB(a5)
	move.w LM_ScrVRes,G_RECORD + R_SCRVRES(a5)
	move.w LM_ScrHRes,G_RECORD + R_SCRHRES(a5)
	| the stripping idiom of 68k code of the era: with the ROM85 test passed, the address is ANDed with Lo3Bytes
	move.l #0x80123456,d0
	btst #6,LM_ROM85
	beq 3f
	and.l LM_Lo3Bytes,d0
3:	move.l d0,G_RECORD + R_STRIP(a5)
	move.l LM_AppParmHandle,a0
	move.l a0,G_RECORD + R_APH(a5)
	move.l a0,d0
	beq 2f
	move.l (a0),a0
	move.l a0,d0
	beq 2f
	move.w (a0),G_RECORD + R_APH_MSG(a5)
	move.w 2(a0),G_RECORD + R_APH_COUNT(a5)
2:
	| QuickDraw: InitGraf sets the globals at A5, then ScreenRow follows qd.screenBits
	pea G_QD_THEPORT(a5)
	.word _InitGraf
	move.w LM_ScreenRow,G_RECORD + R_SCREENROW(a5)
	move.w G_QD_SCREENBITS + 4(a5),G_RECORD + R_ROWBYTES(a5)
	move.l G_QD_THEPORT(a5),G_RECORD + R_THEPORT(a5)
	move.l G_QD_BLACK(a5),G_RECORD + R_BLACK(a5)
	move.l G_QD_WHITE(a5),G_RECORD + R_WHITE(a5)
	move.l G_QD_GRAY(a5),G_RECORD + R_GRAY(a5)

	| what code asks for when it starts: its resource file, a cleared block, and an alert that it may lack
	clr.w -(sp)
	.word _CurResFile
	move.w (sp)+,G_RECORD + R_CURRES(a5)
	move.l #CLEAR_SIZE,d0
	.word _NewHandleClear
	tst.w d0
	bne 5f
	move.l (a0),a0
	move.w #CLEAR_SIZE / 4 - 1,d1
	moveq #0,d0
4:	or.l (a0)+,d0
	dbra d1,4b
	tst.l d0
	bne 5f
	move.w #1,G_RECORD + R_CLEARED(a5)
5:	.word _InitFonts
	.word _InitWindows
	.word _TEInit
	clr.l -(sp)
	.word _InitDialogs
	clr.w -(sp)			| the result
	move.w #NO_ALERT,-(sp)
	clr.l -(sp)			| no filter procedure
	.word _StopAlert
	move.w (sp)+,G_RECORD + R_NOALERT(a5)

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
result_name:	.byte 11
	.ascii "LMG1.result"
