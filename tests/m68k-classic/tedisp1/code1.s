| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the TEDispatch fixture: the selectors of _TEDispatch that are about styles and hooks (TEGetStyleHandle, TESetStyleHandle,
| TEGetStyleScrapHandle, TEUseStyleScrap, TENumStyles, TEStylePaste, TECustomHook, TEFeatureFlag) on a styled and on a plain record.
	.include "tedisp1.inc"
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
	lea G_BUF(a5),a0
	moveq #BUF_ROWS * BUF_ROWBYTES / 4 - 1,d0
2:	clr.l (a0)+
	dbra d0,2b
	lea G_BITS(a5),a0
	lea G_BUF(a5),a1
	move.l a1,(a0)
	move.w #BUF_ROWBYTES,4(a0)
	clr.w 6(a0)
	clr.w 8(a0)
	move.w #BUF_ROWS,10(a0)
	move.w #64,12(a0)
	pea G_PORT(a5)
	.word _OpenPort
	pea G_BITS(a5)
	.word _SetPortBits
	lea G_PORT(a5),a0
	clr.w 16(a0)
	clr.w 18(a0)
	move.w #BUF_ROWS,20(a0)
	move.w #64,22(a0)

	| a plain record has no style record and no style scrap
	clr.l -(sp)
	pea terect(pc)
	pea terect(pc)
	.word _TENew
	move.l (sp)+,G_TE2(a5)
	beq done
	clr.l -(sp)
	move.l G_TE2(a5),-(sp)
	move.w #SEL_GETSTYLEHANDLE,-(sp)
	.word _TEDispatch
	tst.l (sp)+
	bne 3f
	bset #1,G_RECORD + R_FLAGS + 1(a5)
3:	clr.l -(sp)
	move.l G_TE2(a5),-(sp)
	move.w #SEL_GETSTYLESCRAPHANDLE,-(sp)
	.word _TEDispatch
	tst.l (sp)+
	bne 4f
	bset #2,G_RECORD + R_FLAGS + 1(a5)
4:	move.l G_TE2(a5),-(sp)
	.word _TEDispose

	| a styled record with eleven characters
	clr.l -(sp)
	pea terect(pc)
	pea terect(pc)
	.word _TEStyleNew
	move.l (sp)+,G_TE1(a5)
	beq done
	pea hello(pc)
	move.l #11,-(sp)
	move.l G_TE1(a5),-(sp)
	.word _TESetText
	clr.l -(sp)
	move.l G_TE1(a5),-(sp)
	move.w #SEL_GETSTYLEHANDLE,-(sp)
	.word _TEDispatch
	move.l (sp)+,d0
	beq 5f
	bset #0,G_RECORD + R_FLAGS + 1(a5)
	move.l d0,a0
	move.l (a0),a0
	move.w (a0),G_RECORD + R_NRUNS0(a5)
5:
	| the style scrap of the selection (0, 5)
	clr.l -(sp)
	move.l #5,-(sp)
	move.l G_TE1(a5),-(sp)
	.word _TESetSelect
	clr.l -(sp)
	move.l G_TE1(a5),-(sp)
	move.w #SEL_GETSTYLESCRAPHANDLE,-(sp)
	.word _TEDispatch
	move.l (sp)+,d0
	beq 6f
	bset #3,G_RECORD + R_FLAGS + 1(a5)
	move.l d0,a0
	move.l (a0),a0
	move.w (a0),G_RECORD + R_SCRAPN(a5)
6:
	| a style scrap of two elements: bold 12 from 0, italic 14 from 6
	move.l #2 + 2 * 20,d0
	.word _NewHandleClear
	move.l a0,G_SCRAP(a5)
	move.l (a0),a1
	move.w #2,(a1)
	move.b #1,2 + 10(a1)
	move.w #12,2 + 12(a1)
	move.l #6,22(a1)
	move.b #2,22 + 10(a1)
	move.w #14,22 + 12(a1)
	clr.l -(sp)
	move.l #11,-(sp)
	move.l G_SCRAP(a5),-(sp)
	clr.w -(sp)
	move.l G_TE1(a5),-(sp)
	move.w #SEL_USESTYLESCRAP,-(sp)
	.word _TEDispatch
	clr.l -(sp)
	clr.l -(sp)
	move.l #11,-(sp)
	move.l G_TE1(a5),-(sp)
	move.w #SEL_NUMSTYLES,-(sp)
	.word _TEDispatch
	move.l (sp)+,d0
	move.w d0,G_RECORD + R_NUMSTYLES(a5)
	clr.l -(sp)
	move.l G_TE1(a5),-(sp)
	move.w #SEL_GETSTYLEHANDLE,-(sp)
	.word _TEDispatch
	move.l (sp)+,d0
	beq 7f
	move.l d0,G_STY(a5)
	move.l d0,a0
	move.l (a0),a0
	move.w (a0),G_RECORD + R_NRUNS1(a5)
	move.w 24(a0),G_RECORD + R_RUN1START(a5)
7:
	| the style record goes to a second record
	clr.l -(sp)
	pea terect(pc)
	pea terect(pc)
	.word _TEStyleNew
	move.l (sp)+,G_TE2(a5)
	beq 8f
	pea hello(pc)
	move.l #11,-(sp)
	move.l G_TE2(a5),-(sp)
	.word _TESetText
	move.l G_STY(a5),-(sp)
	move.l G_TE2(a5),-(sp)
	move.w #SEL_SETSTYLEHANDLE,-(sp)
	.word _TEDispatch
	clr.l -(sp)
	clr.l -(sp)
	move.l #11,-(sp)
	move.l G_TE2(a5),-(sp)
	move.w #SEL_NUMSTYLES,-(sp)
	.word _TEDispatch
	move.l (sp)+,d0
	move.w d0,G_RECORD + R_NUMSTYLES2(a5)
	move.l G_TE2(a5),-(sp)
	.word _TEDispose
8:
	| TECustomHook swaps the routine at the address with the one that was installed
	move.l #0x12345678,G_HOOK(a5)
	move.w #1,-(sp)
	pea G_HOOK(a5)
	move.l G_TE1(a5),-(sp)
	move.w #SEL_CUSTOMHOOK,-(sp)
	.word _TEDispatch
	move.l G_HOOK(a5),G_RECORD + R_HOOK0(a5)
	move.l #0x11111111,G_HOOK(a5)
	move.w #1,-(sp)
	pea G_HOOK(a5)
	move.l G_TE1(a5),-(sp)
	move.w #SEL_CUSTOMHOOK,-(sp)
	.word _TEDispatch
	move.l G_HOOK(a5),G_RECORD + R_HOOK1(a5)

	| TEStylePaste puts the five copied characters at the end
	clr.l -(sp)
	move.l #5,-(sp)
	move.l G_TE1(a5),-(sp)
	.word _TESetSelect
	move.l G_TE1(a5),-(sp)
	.word _TECopy
	move.l #11,-(sp)
	move.l #11,-(sp)
	move.l G_TE1(a5),-(sp)
	.word _TESetSelect
	move.l G_TE1(a5),-(sp)
	move.w #SEL_STYLEPASTE,-(sp)
	.word _TEDispatch
	move.l G_TE1(a5),a0
	move.l (a0),a1
	move.w TE_LENGTH(a1),G_RECORD + R_TELEN(a5)

	| TEFeatureFlag(teFAutoScroll, teBitSet) answers the previous setting
	clr.w -(sp)
	clr.w -(sp)
	move.w #1,-(sp)
	move.l G_TE1(a5),-(sp)
	move.w #SEL_FEATUREFLAG,-(sp)
	.word _TEDispatch
	move.w (sp)+,G_RECORD + R_FEAT0(a5)
	clr.w -(sp)
	clr.w -(sp)
	move.w #1,-(sp)
	move.l G_TE1(a5),-(sp)
	move.w #SEL_FEATUREFLAG,-(sp)
	.word _TEDispatch
	move.w (sp)+,G_RECORD + R_FEAT1(a5)
	move.l G_TE1(a5),-(sp)
	.word _TEDispose
done:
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
	.even
result_name:	.byte 11
	.ascii "TED1.result"
	.even
terect:		.word 0, 0, 32, 64
hello:		.ascii "Hello world"
