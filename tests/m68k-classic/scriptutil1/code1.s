| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the scriptutil1 fixture: main. Calls the ScriptUtil selectors a Roman-only system serves,
| writes what they answered to the file SCRIPTUTIL1.result in the default directory, then _ExitToShell.
	.include "scriptutil1.inc"
	.text
seg1_start:
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)
	| SetScriptManagerVariable(8, 5): OSErr, verb word, param long
	clr.w -(sp)
	move.w #8,-(sp)
	move.l #5,-(sp)
	move.l #0x8206000A,-(sp)
	.word _ScriptUtil
	move.w (sp)+,G_RECORD + R_SET(a5)
	| GetScriptManagerVariable(8): long result, verb word
	clr.l -(sp)
	move.w #8,-(sp)
	move.l #0x84020008,-(sp)
	.word _ScriptUtil
	move.l (sp)+,G_RECORD + R_GET(a5)
	| FontScript and IntlScript: integer results
	clr.w -(sp)
	move.l #0x82000000,-(sp)
	.word _ScriptUtil
	move.w (sp)+,G_RECORD + R_FONT(a5)
	clr.w -(sp)
	move.l #0x82000002,-(sp)
	.word _ScriptUtil
	move.w (sp)+,G_RECORD + R_INTL(a5)
	| CharType(textbuf, 0) of 'A'
	move.b #'A',G_TMP + 76(a5)
	clr.w -(sp)
	pea G_TMP + 76(a5)
	clr.w -(sp)
	move.l #0x82060012,-(sp)
	.word _ScriptUtil
	move.w (sp)+,G_RECORD + R_CTYPE(a5)
	| SetScriptVariable(0, 4, 5)
	clr.w -(sp)
	clr.w -(sp)
	move.w #4,-(sp)
	move.l #5,-(sp)
	move.l #0x8208000E,-(sp)
	.word _ScriptUtil
	move.w (sp)+,G_RECORD + R_SETSV(a5)
	| SetScriptManagerVariable(1, 5): an odd verb
	clr.w -(sp)
	move.w #1,-(sp)
	move.l #5,-(sp)
	move.l #0x8206000A,-(sp)
	.word _ScriptUtil
	move.w (sp)+,G_RECORD + R_BADVERB(a5)
	| InitDateCache(cache) with a 512-byte cache in a new block
	move.l #512,d0
	.word 0xA11E			| _NewPtr
	move.l a0,a4
	clr.w -(sp)
	move.l a4,-(sp)
	move.l #0x8204FFF8,-(sp)
	.word _ScriptUtil
	move.w (sp)+,G_RECORD + R_CACHE(a5)
	| LongSecondsToDate(&0, &record)
	clr.l G_TMP + 28(a5)
	clr.l G_TMP + 32(a5)
	pea G_TMP + 28(a5)
	pea G_TMP(a5)
	move.l #0x8008FFF0,-(sp)
	.word _ScriptUtil
	move.w G_TMP + 2(a5),G_RECORD + R_YEAR(a5)
	move.w G_TMP + 14(a5),G_RECORD + R_DOW(a5)
	| StringToDate("12/22/2026"): status word; text, length, cache, lengthUsed, record
	clr.w -(sp)
	pea date_text(pc)
	move.l #10,-(sp)
	move.l a4,-(sp)
	pea G_TMP + 40(a5)
	pea G_TMP(a5)
	move.l #0x8214FFF6,-(sp)
	.word _ScriptUtil
	move.w (sp)+,G_RECORD + R_SDSTAT(a5)
	move.w G_TMP + 42(a5),G_RECORD + R_SDUSED(a5)
	move.w G_TMP + 2(a5),G_RECORD + R_SDYEAR(a5)
	move.w G_TMP + 4(a5),G_RECORD + R_SDMONTH(a5)
	move.w G_TMP + 6(a5),G_RECORD + R_SDDAY(a5)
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

date_text:	.ascii "12/22/2026"
	.even

result_name:	.byte 18
	.ascii "SCRIPTUTIL1.result"
